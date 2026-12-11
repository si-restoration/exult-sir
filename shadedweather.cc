/*
 *  shadedweather.cc - Weather in the "shaded light" renderer.
 *
 *  Copyright (C) 2025  The Exult Team
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation; either version 2 of the License, or
 *  (at your option) any later version.
 *
 *  This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with this program; if not, write to the Free Software
 *  Foundation, Inc., 59 Temple Place - Suite 330, Boston, MA 02111-1307, USA.
 */

#ifdef HAVE_CONFIG_H
#	include <config.h>
#endif

#include "shadedweather.h"

#include "endianio.h"

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <iostream>
#include <limits>
#include <sstream>
#include <string>

namespace {
	// Visit the pixels of an RLE frame painted at its origin, as
	// Image_buffer8::paint_rle reads it: visit(x, y) per pixel, x and y
	// relative to the origin.
	template <typename Visit>
	void For_rle_pixels(const unsigned char* rle, Visit&& visit) {
		const uint8* in = rle;
		int          scanlen;
		while ((scanlen = little_endian::Read2(in)) != 0) {
			const int encoded = scanlen & 1;
			scanlen           = scanlen >> 1;
			const int scanx   = static_cast<sint16>(little_endian::Read2(in));
			const int scany   = static_cast<sint16>(little_endian::Read2(in));
			if (!encoded) {
				for (int i = 0; i < scanlen; i++) {
					visit(scanx + i, scany);
				}
				in += scanlen;
				continue;
			}
			for (int b = 0; b < scanlen;) {
				unsigned char bcnt   = Read1(in);
				const int     repeat = bcnt & 1;
				bcnt                 = bcnt >> 1;
				for (int i = 0; i < bcnt; i++) {
					visit(scanx + b + i, scany);
				}
				in += repeat ? 1 : bcnt;
				b += bcnt;
			}
		}
	}

	// One box blur pass of radius r over a w x h byte image, along x
	// (step 1) or y (step w), rounding to nearest.
	void Box_blur(std::vector<uint8_t>& img, int w, int h, int r, bool along_x) {
		const int            n     = along_x ? w : h;
		const int            lines = along_x ? h : w;
		const int            step  = along_x ? 1 : w;
		const int            width = 2 * r + 1;
		std::vector<uint8_t> line(static_cast<size_t>(n));
		for (int l = 0; l < lines; l++) {
			const size_t base = along_x ? static_cast<size_t>(l) * static_cast<size_t>(w) : static_cast<size_t>(l);
			for (int i = 0; i < n; i++) {
				line[static_cast<size_t>(i)] = img[base + static_cast<size_t>(i) * static_cast<size_t>(step)];
			}
			int sum = 0;
			for (int i = -r; i <= r; i++) {
				sum += i >= 0 && i < n ? line[static_cast<size_t>(i)] : 0;
			}
			for (int i = 0; i < n; i++) {
				img[base + static_cast<size_t>(i) * static_cast<size_t>(step)] = static_cast<uint8_t>((sum + width / 2) / width);
				const int out                                                  = i - r;
				const int in                                                   = i + r + 1;
				sum -= out >= 0 ? line[static_cast<size_t>(out)] : 0;
				sum += in < n ? line[static_cast<size_t>(in)] : 0;
			}
		}
	}

	// The relit DAY index nearest lab for the fog tables: CIELAB with
	// lightness and hue weighted 4 (chroma 1).  Fog greys DAY's colours, and
	// DAY has few greyed blues: with hue weighted 1 a fogged night sea
	// matched dark magentas of the same lightness.
	int Nearest_fog_colour(const float (*pal_lab)[3], const float lab[3]) {
		int         best      = 1;
		float       best_dist = std::numeric_limits<float>::max();
		const float c1        = std::sqrt(lab[1] * lab[1] + lab[2] * lab[2]);
		for (int i = 1; i <= shaded_last_lit_index; i++) {
			const float dl   = lab[0] - pal_lab[i][0];
			const float da   = lab[1] - pal_lab[i][1];
			const float db   = lab[2] - pal_lab[i][2];
			const float dc   = c1 - std::sqrt(pal_lab[i][1] * pal_lab[i][1] + pal_lab[i][2] * pal_lab[i][2]);
			const float dh2  = std::max(da * da + db * db - dc * dc, 0.0f);
			const float dist = 4.0f * dl * dl + dc * dc + 4.0f * dh2;
			if (dist < best_dist) {
				best      = i;
				best_dist = dist;
			}
		}
		return best;
	}

	std::string Fmt(double v, int prec = 3) {
		std::ostringstream out;
		out << std::fixed << std::setprecision(prec) << v;
		return out.str();
	}
}    // namespace

/*
 *  The sky map: chamfer distances (1, sqrt 2) from the open columns, in
 *  two forward and backward raster sweeps through columns clear at lift 1.
 */

void Shaded_cpu::build_sky_open(const Shaded_grid_volume& vol, float fade_tiles, std::vector<uint8_t>& open) {
	const int w = vol.size_x;
	const int h = vol.size_y;
	open.assign(static_cast<size_t>(std::max(w, 0)) * static_cast<size_t>(std::max(h, 0)), 0);
	if (w <= 0 || h <= 0 || vol.sky.size() < open.size()) {
		return;
	}
	constexpr float      unreached = std::numeric_limits<float>::max();
	constexpr float      diag      = 1.41421356f;
	const int            lift      = std::min(1, vol.size_z - 1);
	std::vector<float>   dist(open.size(), unreached);
	std::vector<uint8_t> pass(open.size(), 0);
	for (int y = 0; y < h; y++) {
		for (int x = 0; x < w; x++) {
			const size_t i = static_cast<size_t>(y) * static_cast<size_t>(w) + static_cast<size_t>(x);
			dist[i]        = vol.sky[i] == 0 ? 0.0f : unreached;
			pass[i]        = vol.opacity(x, y, lift) < shaded_grid_sky_threshold ? 1 : 0;
		}
	}
	auto at = [&](int x, int y) {
		return x < 0 || y < 0 || x >= w || y >= h ? unreached
												  : dist[static_cast<size_t>(y) * static_cast<size_t>(w) + static_cast<size_t>(x)];
	};
	auto relax = [&](int x, int y, int sx, int sy) {
		const size_t i = static_cast<size_t>(y) * static_cast<size_t>(w) + static_cast<size_t>(x);
		if (dist[i] == 0.0f || !pass[i]) {
			return;
		}
		dist[i] = std::min(
				{dist[i], at(x - sx, y) + 1.0f, at(x, y - sy) + 1.0f, at(x - sx, y - sy) + diag, at(x + sx, y - sy) + diag});
	};
	// Twice: a path round a corner may need a second pair of sweeps.
	for (int round = 0; round < 2; round++) {
		for (int y = 0; y < h; y++) {
			for (int x = 0; x < w; x++) {
				relax(x, y, 1, 1);
			}
		}
		for (int y = h - 1; y >= 0; y--) {
			for (int x = w - 1; x >= 0; x--) {
				relax(x, y, -1, -1);
			}
		}
	}
	for (size_t i = 0; i < open.size(); i++) {
		if (dist[i] == 0.0f) {
			open[i] = 255;
		} else if (fade_tiles > 0.0f && dist[i] < fade_tiles) {
			open[i] = static_cast<uint8_t>(std::clamp(std::lround(255.0f * (1.0f - dist[i] / fade_tiles)), 0L, 255L));
		}
	}
}

/*
 *  The sun's shadow ceilings: for each column, a walk towards the sun over
 *  the columns' cover heights (a sweep of a shadow over a height map, at
 *  the grid's resolution, so a tile row costs a few operations a tile).
 */
void Shaded_cpu::build_sun_near(
		int w, int h, const std::vector<float>& solid, const std::vector<uint8_t>& canopy_op, std::vector<float>& near_max,
		std::vector<uint8_t>& near_op) {
	const size_t count = static_cast<size_t>(std::max(w, 0)) * static_cast<size_t>(std::max(h, 0));
	near_max.assign(count, -1e30f);
	near_op.assign(count, 0);
	if (count == 0 || solid.size() < count || canopy_op.size() < count) {
		near_max.clear();
		near_op.clear();
		return;
	}
	for (int y = 0; y < h; y++) {
		for (int x = 0; x < w; x++) {
			float   m  = -1e30f;
			uint8_t op = 0;
			for (int yy = std::max(y - 1, 0); yy <= std::min(y + 1, h - 1); yy++) {
				for (int xx = std::max(x - 1, 0); xx <= std::min(x + 1, w - 1); xx++) {
					const size_t j = static_cast<size_t>(yy) * static_cast<size_t>(w) + static_cast<size_t>(xx);
					m              = std::max(m, solid[j]);
					op             = std::max(op, canopy_op[j]);
				}
			}
			const size_t i = static_cast<size_t>(y) * static_cast<size_t>(w) + static_cast<size_t>(x);
			near_max[i]    = m;
			near_op[i]     = op;
		}
	}
}

void Shaded_cpu::build_sun_ceiling(
		const Shaded_grid_volume& vol, float dx, float dy, float slope, int max_tiles, std::vector<float>& solid,
		std::vector<float>& canopy, std::vector<uint8_t>& canopy_op) {
	const int       w     = vol.size_x;
	const int       h     = vol.size_y;
	const size_t    count = static_cast<size_t>(std::max(w, 0)) * static_cast<size_t>(std::max(h, 0));
	constexpr float clear = -8.0f;
	solid.assign(count, clear);
	canopy.assign(count, clear);
	canopy_op.assign(count, 0);
	std::vector<uint8_t> own_op(count, 0);    // Opacity of the canopy over each column.
	if (count == 0 || vol.sky.size() < count || slope <= 0.0f) {
		return;
	}
	// The canopy's top and opacity over each column.
	std::vector<uint8_t> canopy_top(count, 0);
	for (int y = 0; y < h; y++) {
		for (int x = 0; x < w; x++) {
			const size_t i = static_cast<size_t>(y) * static_cast<size_t>(w) + static_cast<size_t>(x);
			for (int z = vol.size_z - 1; z >= 0; z--) {
				const size_t c = vol.index(x, y, z);
				if ((vol.cells[c + 1] & shaded_cell_canopy) && vol.cells[c] >= 24) {
					canopy_top[i] = static_cast<uint8_t>(z + 1);
					own_op[i]     = vol.cells[c];
					break;
				}
			}
		}
	}
	// One step along the major axis is a tile; the ray moves in the other
	// by the ratio.  s tiles along the ray have climbed s * slope lifts,
	// which tops the grid (shaded_grid_lifts) at last.
	const float major = std::max(std::fabs(dx), std::fabs(dy));
	if (major < 1e-4f) {
		return;
	}
	const float sx    = dx / major;
	const float sy    = dy / major;
	const float per   = 1.0f / major;    // Tiles of ray per step.
	const int   steps = std::min(max_tiles, static_cast<int>(std::ceil(static_cast<float>(shaded_grid_lifts) / (slope * per))) + 1);
	for (int y = 0; y < h; y++) {
		for (int x = 0; x < w; x++) {
			const size_t i  = static_cast<size_t>(y) * static_cast<size_t>(w) + static_cast<size_t>(x);
			float        hs = clear;
			float        hc = clear;
			uint8_t      op = 0;
			for (int k = 1; k <= steps; k++) {
				const int nx = static_cast<int>(std::floor(static_cast<float>(x) + sx * static_cast<float>(k) + 0.5f));
				const int ny = static_cast<int>(std::floor(static_cast<float>(y) + sy * static_cast<float>(k) + 0.5f));
				if (nx < 0 || ny < 0 || nx >= w || ny >= h) {
					break;
				}
				const size_t j    = static_cast<size_t>(ny) * static_cast<size_t>(w) + static_cast<size_t>(nx);
				const float  rise = std::max(static_cast<float>(k) * per - 0.5f, 0.0f) * slope;
				if (vol.sky[j] > 0) {
					hs = std::max(hs, static_cast<float>(vol.sky[j]) - rise);
				}
				if (canopy_top[j] > 0) {
					const float v = static_cast<float>(canopy_top[j]) - rise;
					if (v > hc) {
						hc = v;
						op = own_op[j];
					}
				}
			}
			solid[i]     = hs;
			canopy[i]    = hc;
			canopy_op[i] = hc > clear ? op : 0;
		}
	}
}

/*
 *  The daylight map: chamfer distances from the open columns, through
 *  covered columns that are clear at lift 1 (cost 1 a tile) or walls with
 *  an opening (cost 1 + window_cost).
 */
void Shaded_cpu::build_day_open(const Shaded_grid_volume& vol, float reach_tiles, float window_cost, std::vector<uint8_t>& open) {
	const int w = vol.size_x;
	const int h = vol.size_y;
	open.assign(static_cast<size_t>(std::max(w, 0)) * static_cast<size_t>(std::max(h, 0)), 0);
	if (w <= 0 || h <= 0 || vol.sky.size() < open.size() || reach_tiles <= 0.0f) {
		return;
	}
	constexpr float    unreached = std::numeric_limits<float>::max();
	constexpr float    diag      = 1.41421356f;
	const int          lift      = std::min(1, vol.size_z - 1);
	std::vector<float> dist(open.size(), unreached);
	std::vector<float> cost(open.size(), 0.0f);    // 0: cannot be crossed.
	for (int y = 0; y < h; y++) {
		for (int x = 0; x < w; x++) {
			const size_t i = static_cast<size_t>(y) * static_cast<size_t>(w) + static_cast<size_t>(x);
			dist[i]        = vol.sky[i] == 0 ? 0.0f : unreached;
			if (vol.opacity(x, y, lift) < shaded_grid_sky_threshold) {
				cost[i] = 1.0f;
			} else {
				// A wall: a gap in it (clear, with solid below and above)
				// lets daylight through.
				bool below = false;
				bool gap   = false;
				for (int z = 0; z < vol.size_z; z++) {
					const bool solid = vol.opacity(x, y, z) >= shaded_grid_sky_threshold;
					if (solid && gap) {
						cost[i] = 1.0f + window_cost;
						break;
					}
					below = below || solid;
					gap   = !solid && below;
				}
			}
		}
	}
	auto at = [&](int x, int y) {
		return x < 0 || y < 0 || x >= w || y >= h ? unreached
												  : dist[static_cast<size_t>(y) * static_cast<size_t>(w) + static_cast<size_t>(x)];
	};
	auto relax = [&](int x, int y, int sx, int sy) {
		const size_t i = static_cast<size_t>(y) * static_cast<size_t>(w) + static_cast<size_t>(x);
		if (dist[i] == 0.0f || cost[i] <= 0.0f) {
			return;
		}
		const float c = cost[i];
		dist[i]       = std::min(
                {dist[i], at(x - sx, y) + c, at(x, y - sy) + c, at(x - sx, y - sy) + diag * c, at(x + sx, y - sy) + diag * c});
	};
	for (int round = 0; round < 2; round++) {
		for (int y = 0; y < h; y++) {
			for (int x = 0; x < w; x++) {
				relax(x, y, 1, 1);
			}
		}
		for (int y = h - 1; y >= 0; y--) {
			for (int x = w - 1; x >= 0; x--) {
				relax(x, y, -1, -1);
			}
		}
	}
	for (size_t i = 0; i < open.size(); i++) {
		if (dist[i] == 0.0f) {
			open[i] = 255;
		} else if (dist[i] < reach_tiles) {
			open[i] = static_cast<uint8_t>(std::clamp(std::lround(255.0f * (1.0f - dist[i] / reach_tiles)), 0L, 255L));
		}
	}
}

/*
 *  The cloud cover on a grid: the per-pixel cover at each grid point.
 */
void Shaded_cpu::build_cloud_map(const Shaded_weather_set& set, int x0, int y0, int w, int h, int cell, Shaded_cloud_map& out) {
	out.x0       = x0;
	out.y0       = y0;
	out.w        = std::max(w, 1);
	out.h        = std::max(h, 1);
	out.cell     = std::max(cell, 1);
	const int gw = out.grid_w();
	const int gh = out.grid_h();
	out.cover.assign(static_cast<size_t>(gw) * static_cast<size_t>(gh), 0.0f);
	if (set.clouds.empty()) {
		return;
	}
	for (int j = 0; j < gh; j++) {
		const float py = static_cast<float>(y0 + j * out.cell) / static_cast<float>(c_tilesize);
		for (int i = 0; i < gw; i++) {
			const float px = static_cast<float>(x0 + i * out.cell) / static_cast<float>(c_tilesize);
			out.cover[static_cast<size_t>(j) * static_cast<size_t>(gw) + static_cast<size_t>(i)]
					= Shaded_cloud_cover_pixels(set, Shaded_point{px, py, 0.0f});
		}
	}
}

/*
 *  A cloud frame's soft mask.  The padding is twice the blur radius, the
 *  reach of two box passes, so the soft edge is never cut off.
 */

void Shaded_cpu::build_cloud_mask(
		const unsigned char* rle, int xleft, int yabove, int w, int h, int blur, std::vector<uint8_t>& data,
		Shaded_cloud_mask& mask) {
	blur          = std::max(blur, 0);
	const int pad = 2 * blur;
	mask.x0       = -xleft - pad;
	mask.y0       = -yabove - pad;
	mask.w        = std::max(w, 0) + 2 * pad;
	mask.h        = std::max(h, 0) + 2 * pad;
	mask.offset   = static_cast<uint32_t>(data.size());
	std::vector<uint8_t> img(static_cast<size_t>(mask.w) * static_cast<size_t>(mask.h), 0);
	For_rle_pixels(rle, [&](int x, int y) {
		const int mx = x - mask.x0;
		const int my = y - mask.y0;
		if (mx >= 0 && my >= 0 && mx < mask.w && my < mask.h) {
			img[static_cast<size_t>(my) * static_cast<size_t>(mask.w) + static_cast<size_t>(mx)] = 255;
		}
	});
	if (blur > 0) {
		for (int pass = 0; pass < 2; pass++) {
			Box_blur(img, mask.w, mask.h, blur, true);
			Box_blur(img, mask.w, mask.h, blur, false);
		}
	}
	data.insert(data.end(), img.begin(), img.end());
}

/*
 *  The fog tables: FOG as DAY mixed with a flat fog colour, fitted by
 *  least squares, then every (amount, light) row matched back to DAY.
 */

void Shaded_cpu::build_fog_tables(const uint8_t* day768, const uint8_t* fog768, float& fog_mix, float colour[3], uint8_t* table) {
	constexpr int first = 1;
	constexpr int last  = shaded_last_lit_index;
	constexpr int count = last - first + 1;
	float         a_sum = 0.0f;
	float         b[3];
	for (int c = 0; c < 3; c++) {
		double sx = 0, sy = 0, sxx = 0, sxy = 0;
		for (int i = first; i <= last; i++) {
			const double x = day768[3 * i + c];
			const double y = fog768[3 * i + c];
			sx += x;
			sy += y;
			sxx += x * x;
			sxy += x * y;
		}
		const double var = sxx - sx * sx / count;
		const double a   = var > 1e-9 ? (sxy - sx * sy / count) / var : 1.0;
		b[c]             = static_cast<float>((sy - a * sx) / count);
		a_sum += static_cast<float>(a);
	}
	fog_mix = std::clamp(1.0f - a_sum / 3.0f, 0.05f, 0.95f);
	for (int c = 0; c < 3; c++) {
		colour[c] = std::clamp(b[c] / fog_mix, 0.0f, 63.0f);
	}
	float day_lab[last + 1][3] = {};
	for (int i = first; i <= last; i++) {
		colour_lab(day768[3 * i], day768[3 * i + 1], day768[3 * i + 2], day_lab[i]);
	}
	for (int code = 0; code < shaded_fog_rows; code++) {
		uint8_t* row = table + code * 256;
		for (int i = 0; i < 256; i++) {
			row[i] = static_cast<uint8_t>(i);
		}
		const int fk = code & 7;
		const int fl = code >> 3;
		if (fk == 0) {
			continue;
		}
		const float amount = static_cast<float>(fk) / 8.0f;
		const float light  = static_cast<float>(fl) / 7.0f;
		for (int i = first; i <= last; i++) {
			int mixed[3];
			for (int c = 0; c < 3; c++) {
				const float v = static_cast<float>(day768[3 * i + c]) * (1.0f - amount) + colour[c] * light * amount;
				mixed[c]      = static_cast<int>(std::lround(v));
			}
			float lab[3];
			colour_lab(mixed[0], mixed[1], mixed[2], lab);
			row[i] = static_cast<uint8_t>(Nearest_fog_colour(day_lab, lab));
		}
	}
}

float Shaded_cpu::flash_grid_transmittance(const Shaded_grid_volume& vol, const Shaded_point& p, const Shaded_point& target) {
	const Shaded_grid_ray ray{
			{     p.x,      p.y,      p.z, 0.0f},
            {target.x, target.y, target.z, 0.0f}
    };
	return Shaded_grid_cpu::trace(vol, ray, 0).transmittance;
}

/*
 *  The flash tables: each relit DAY colour mixed towards its LIGHTNING
 *  colour in 7 steps, matched back to DAY as the remap tables are.
 */

void Shaded_cpu::build_flash_table(const uint8_t* day768, const uint8_t* lightning768, uint8_t* table) {
	constexpr int first                = 1;
	constexpr int last                 = shaded_last_lit_index;
	float         day_lab[last + 1][3] = {};
	for (int i = first; i <= last; i++) {
		colour_lab(day768[3 * i], day768[3 * i + 1], day768[3 * i + 2], day_lab[i]);
	}
	for (int k = 0; k < shaded_flash_rows; k++) {
		uint8_t* row = table + k * 256;
		for (int i = 0; i < 256; i++) {
			row[i] = static_cast<uint8_t>(i);
		}
		if (k == 0) {
			continue;
		}
		const float t = static_cast<float>(k) / static_cast<float>(shaded_flash_rows - 1);
		for (int i = first; i <= last; i++) {
			int mixed[3];
			for (int c = 0; c < 3; c++) {
				const float v
						= static_cast<float>(day768[3 * i + c]) * (1.0f - t) + static_cast<float>(lightning768[3 * i + c]) * t;
				mixed[c] = static_cast<int>(std::lround(v));
			}
			float lab[3];
			colour_lab(mixed[0], mixed[1], mixed[2], lab);
			row[i] = static_cast<uint8_t>(nearest_colour_lab(day_lab, lab, first, last));
		}
	}
}

/*
 *  The pixels a rain drop or snowflake paints, translucent ones too.
 */

void Shaded_cpu::mark_spans(Shaded_scene_buffers& buf, const Shaded_rect& clip, const unsigned char* rle, int xoff, int yoff) {
	const int right  = clip.x + clip.w;
	const int bottom = clip.y + clip.h;
	For_rle_pixels(rle, [&](int x, int y) {
		const int px = xoff + x;
		const int py = yoff + y;
		if (px >= clip.x && px < right && py >= clip.y && py < bottom) {
			buf.particle_mask[static_cast<size_t>(buf.index(px, py))] = 1;
		}
	});
}

/*
 *  Synthetic tests: a roofed room with a doorway, a closed room, and a
 *  hand-made square cloud frame; with the game's palettes, the fog and
 *  flash tables.
 */

int Shaded_weather_selftest(const uint8_t* day768, const uint8_t* fog768, const uint8_t* lightning768) {
	int  passed   = 0;
	int  failures = 0;
	auto report   = [&](bool ok, const std::string& name, const std::string& detail) {
        (ok ? passed : failures)++;
        std::cout << "SHADED-WEATHER: TEST " << (ok ? "PASS " : "FAIL ") << name << " " << detail << std::endl;
	};
	// Room A: walls x, y 4..12 at lifts 0-4, a roof at lift 5 over the
	// inside (5..11), a doorway at (8, 12).  Room B: walls 15..21, roof over
	// 16..20, no way in.
	Shaded_grid_volume vol;
	vol.origin_tx = 1000;
	vol.origin_ty = 2000;
	vol.resize(24, 24, shaded_grid_lifts);
	constexpr static uint8_t wall = shaded_cell_solid | shaded_cell_object;
	auto                     room = [&vol](int lo, int hi) {
        for (int i = lo; i <= hi; i++) {
            vol.stamp_box(i, lo, 0, i, lo, 4, 255, wall);
            vol.stamp_box(i, hi, 0, i, hi, 4, 255, wall);
            vol.stamp_box(lo, i, 0, lo, i, 4, 255, wall);
            vol.stamp_box(hi, i, 0, hi, i, 4, 255, wall);
        }
        vol.stamp_box(lo + 1, lo + 1, 5, hi - 1, hi - 1, 5, 255, wall | shaded_cell_roof);
	};
	room(4, 12);
	room(15, 21);
	for (int z = 0; z <= 4; z++) {
		vol.cells[vol.index(8, 12, z)]     = 0;
		vol.cells[vol.index(8, 12, z) + 1] = 0;
	}
	vol.rebuild_sky(0, 0, vol.size_x, vol.size_y, shaded_grid_sky_threshold);
	constexpr float      fade = 3.0f;
	std::vector<uint8_t> open;
	Shaded_cpu::build_sky_open(vol, fade, open);
	auto at = [&open, &vol](int x, int y) {
		return static_cast<int>(open[static_cast<size_t>(y) * static_cast<size_t>(vol.size_x) + static_cast<size_t>(x)]);
	};
	auto close_to = [](int v, double want) {
		return std::abs(static_cast<double>(v) - want) <= 2.0;
	};
	report(at(2, 2) == 255 && at(8, 13) == 255 && at(8, 12) == 255 && at(23, 0) == 255, "open-outside",
		   "open(2,2)=" + std::to_string(at(2, 2)) + " doorway=" + std::to_string(at(8, 12)));
	report(close_to(at(8, 11), 255.0 - 255.0 / 3.0), "open-doorway-1", "open(8,11)=" + std::to_string(at(8, 11)) + " want 170");
	report(close_to(at(7, 11), 255.0 * (1.0 - 1.41421356 / 3.0)), "open-doorway-diagonal",
		   "open(7,11)=" + std::to_string(at(7, 11)) + " want 135");
	report(at(8, 8) == 0 && at(8, 9) == 0 && at(6, 6) == 0, "open-deep-inside",
		   "open(8,9)=" + std::to_string(at(8, 9)) + " open(8,8)=" + std::to_string(at(8, 8)));
	bool closed = true;
	for (int y = 15; y <= 21; y++) {
		for (int x = 15; x <= 21; x++) {
			closed = closed && at(x, y) == 0;
		}
	}
	report(closed, "open-closed-room", "open(18,18)=" + std::to_string(at(18, 18)));
	// Behind the wall beside the doorway: only the way round through the
	// doorway counts (3.41 tiles: 0), not 2 tiles through the wall (85).
	report(at(5, 11) == 0 && close_to(at(6, 11), 255.0 * (1.0 - 2.41421356 / 3.0)) && at(7, 12) == 0, "open-no-wall-leak",
		   "open(5,11)=" + std::to_string(at(5, 11)) + " open(6,11)=" + std::to_string(at(6, 11)) + " want 0, 50");
	// The per-pixel factor.
	Shaded_weather_set set;
	set.grid    = &vol;
	set.open_w  = vol.size_x;
	set.open_h  = vol.size_y;
	set.open_tx = vol.origin_tx;
	set.open_ty = vol.origin_ty;
	set.open    = open;
	const Shaded_normalf up{0.0f, 0.0f, 1.0f};
	const Shaded_normalf south{0.0f, 1.0f, 0.0f};
	auto                 o = [&set](float x, float y, float z, const Shaded_normalf& n) {
        return Shaded_weather_open(
                set, Shaded_point{static_cast<float>(set.open_tx) + x, static_cast<float>(set.open_ty) + y, z}, n);
	};
	const float roof_top = o(8.5f, 8.5f, 6.0f, up);
	const float floor_in = o(8.5f, 6.5f, 0.0f, up);
	const float wall_out = o(6.5f, 13.0f, 2.0f, south);
	const float wall_in  = o(8.5f, 5.0f, 2.0f, south);
	const float ground   = o(2.5f, 2.5f, 0.0f, up);
	report(roof_top == 1.0f, "weather-open-roof-top", "O=" + Fmt(roof_top));
	report(floor_in == 0.0f, "weather-open-floor-inside", "O=" + Fmt(floor_in));
	report(wall_out == 1.0f, "weather-open-south-face-outside", "O=" + Fmt(wall_out));
	report(wall_in == 0.0f, "weather-open-north-wall-inside", "O=" + Fmt(wall_in));
	report(ground == 1.0f, "weather-open-ground", "O=" + Fmt(ground));
	Shaded_weather_set none;
	report(o(8.5f, 6.5f, 0.0f, up) == 0.0f && Shaded_weather_open(none, Shaded_point{1008.5f, 2006.5f, 0.0f}, up) == 1.0f,
		   "weather-open-no-grid", "O(no grid)=" + Fmt(Shaded_weather_open(none, Shaded_point{1008.5f, 2006.5f, 0.0f}, up)));
	// A 16 x 16 square frame round its origin (rows -8..7, plain runs).
	std::vector<unsigned char> rle;
	auto                       put2 = [&rle](int v) {
        rle.push_back(static_cast<unsigned char>(v & 0xff));
        rle.push_back(static_cast<unsigned char>((v >> 8) & 0xff));
	};
	for (int y = -8; y < 8; y++) {
		put2(16 << 1);
		put2(-8);
		put2(y);
		rle.insert(rle.end(), 16, 5);
	}
	put2(0);
	constexpr int        blur = 3;
	std::vector<uint8_t> data(7, 0);    // Something before it: offsets are honoured.
	Shaded_cloud_mask    mask;
	Shaded_cpu::build_cloud_mask(rle.data(), 8, 8, 16, 16, blur, data, mask);
	auto mval = [&](int x, int y) {
		const int mx = x - mask.x0;
		const int my = y - mask.y0;
		if (mx < 0 || my < 0 || mx >= mask.w || my >= mask.h) {
			return 0;
		}
		return static_cast<int>(
				data[mask.offset + static_cast<size_t>(my) * static_cast<size_t>(mask.w) + static_cast<size_t>(mx)]);
	};
	const int centre = mval(0, 0);
	const int edge   = mval(7, 0);    // Last painted column.
	const int out    = mval(7 + 2 * blur + 1, 0);
	const int corner = mval(mask.x0, mask.y0);
	bool      mono   = true;
	for (int x = 0; x < mask.x0 + mask.w; x++) {
		mono = mono && mval(x + 1, 0) <= mval(x, 0);
	}
	report(mask.offset == 7 && mask.w == 16 + 4 * blur && mask.x0 == -8 - 2 * blur, "cloud-mask-layout",
		   "offset=" + std::to_string(mask.offset) + " w=" + std::to_string(mask.w) + " x0=" + std::to_string(mask.x0));
	report(centre == 255, "cloud-mask-centre", "centre=" + std::to_string(centre));
	report(out == 0 && corner == 0, "cloud-mask-outside", "outside=" + std::to_string(out) + " corner=" + std::to_string(corner));
	report(edge > 0 && edge < 255, "cloud-mask-edge", "edge=" + std::to_string(edge));
	report(mono, "cloud-mask-monotonic", "row 0 non-increasing towards the edge");
	// The cover lookup: a cloud with its origin at world pixel (800, 1600).
	set.masks.push_back(mask);
	set.mask_data = data;
	set.clouds.push_back(Shaded_cloud{800.0f, 1600.0f, 0, 0});
	const float under = Shaded_cloud_cover(set, Shaded_point{100.0625f, 200.0625f, 0.0f});
	const float away  = Shaded_cloud_cover(set, Shaded_point{110.0f, 200.0f, 0.0f});
	set.clouds.push_back(Shaded_cloud{800.0f, 1600.0f, 0, 0});
	const float twice = Shaded_cloud_cover(set, Shaded_point{100.0625f, 200.0625f, 0.0f});
	report(under == 1.0f && away == 0.0f && twice == 1.0f, "cloud-cover",
		   "under=" + Fmt(under) + " away=" + Fmt(away) + " two clouds=" + Fmt(twice));
	// The coarse cover map against the per-pixel cover, at 1000 random
	// points over and round the cloud (a pixel position (800, 1600) is world
	// tile (100, 200)), and a world away.
	{
		set.clouds.pop_back();    // One cloud: the edges are the soft part.
		uint32_t rng  = 12345u;
		auto     next = [&rng]() {
            rng ^= rng << 13;
            rng ^= rng >> 17;
            rng ^= rng << 5;
            return static_cast<float>(rng & 0xffffu) / 65536.0f;
		};
		Shaded_cloud_map exact, coarse;
		Shaded_cpu::build_cloud_map(set, 760, 1560, 100, 100, 1, exact);
		Shaded_cpu::build_cloud_map(set, 760, 1560, 100, 100, 4, coarse);
		bool   same1 = true, wrapped = true;
		double max_err = 0.0, sum_err = 0.0;
		for (int i = 0; i < 1000; i++) {
			// Sixteenths: exact a world away too.
			const float wx   = 760.0f + std::floor(next() * 1600.0f) / 16.0f;
			const float wy   = 1560.0f + std::floor(next() * 1600.0f) / 16.0f;
			const float want = Shaded_cloud_cover(set, Shaded_point{wx / 8.0f, wy / 8.0f, 0.0f});
			same1            = same1 && exact.sample(wx, wy) == want;
			wrapped          = wrapped && exact.sample(wx + static_cast<float>(shaded_world_pixels), wy) == want
					  && exact.sample(wx, wy - static_cast<float>(shaded_world_pixels)) == want;
			const double err = std::abs(static_cast<double>(coarse.sample(wx, wy)) - static_cast<double>(want));
			max_err          = std::max(max_err, err);
			sum_err += err;
		}
		report(same1, "cloud-map-cell1", "cell 1 equals the per-pixel cover at 1000 points");
		report(wrapped, "cloud-map-wrap", "a position a world away gives the same cover");
		report(max_err <= 0.2, "cloud-map-error",
			   "cell 4: max error " + Fmt(static_cast<float>(max_err)) + " mean " + Fmt(static_cast<float>(sum_err / 1000.0)));
		report(coarse.sample(0.0f, 0.0f) < 0.0f, "cloud-map-outside", "outside the rectangle is -1");
		// A cloud over the world's edge: pixel x = world - 4, so it also covers the first pixels of the next lap.
		Shaded_weather_set edge;
		edge.masks     = set.masks;
		edge.mask_data = set.mask_data;
		edge.clouds.push_back(Shaded_cloud{static_cast<float>(shaded_world_pixels - 4), 1600.0f, 0, 0});
		Shaded_cloud_map em;
		Shaded_cpu::build_cloud_map(edge, shaded_world_pixels - 40, 1560, 80, 100, 1, em);
		bool edge_ok = true;
		for (int i = 0; i < 1000; i++) {
			const float wx   = static_cast<float>(shaded_world_pixels - 40) + std::floor(next() * 79.0f * 16.0f) / 16.0f;
			const float wy   = 1560.0f + std::floor(next() * 99.0f * 16.0f) / 16.0f;
			const float want = Shaded_cloud_cover(edge, Shaded_point{wx / 8.0f, wy / 8.0f, 0.0f});
			edge_ok = edge_ok && em.sample(wx, wy) == want && em.sample(wx - static_cast<float>(shaded_world_pixels), wy) == want;
		}
		report(edge_ok, "cloud-map-world-edge", "a map over the world's edge matches the per-pixel cover, either lap");
		Shaded_weather_set empty;
		Shaded_cloud_map   zero;
		Shaded_cpu::build_cloud_map(empty, 0, 0, 64, 64, 4, zero);
		bool all_zero = !zero.cover.empty() && zero.sample(10.0f, 10.0f) == 0.0f;
		for (const float v : zero.cover) {
			all_zero = all_zero && v == 0.0f;
		}
		report(all_zero, "cloud-map-no-clouds", "no clouds: cover 0 everywhere");
		set.clouds.push_back(Shaded_cloud{800.0f, 1600.0f, 0, 0});
	}
	// The fog factor round an Avatar at (100.5, 200.5) on the ground.
	Shaded_light_params fp;
	fp.fog_mix       = 0.5f;
	fp.fog_variation = 0.0f;    // Patches tested below.
	fp.avatar_x      = 100.5f;
	fp.avatar_y      = 200.5f;
	auto fog_at      = [&fp](float dx, float z, float open) {
        return Shaded_fog_factor(fp, Shaded_point{fp.avatar_x + dx, fp.avatar_y, z}, open);
	};
	const float f_closed = fog_at(20.0f, 0.0f, 0.0f);
	const float f_clear  = fog_at(fp.fog_clear - 0.25f, 0.0f, 1.0f);
	const float f_near   = fog_at(4.0f, 0.0f, 1.0f);
	const float f_mid    = fog_at(8.0f, 0.0f, 1.0f);
	const float f_far    = fog_at(30.0f, 0.0f, 1.0f);
	const float f_high   = fog_at(8.0f, 4.0f, 1.0f);
	const float f_crop   = fog_at(8.0f, 2.0f, 1.0f);
	const float f_avatar = fog_at(0.0f, 0.0f, 1.0f);
	const float f_wrap   = Shaded_fog_factor(fp, Shaded_point{fp.avatar_x + 8.0f + c_num_tiles, fp.avatar_y, 0.0f}, 1.0f);
	report(f_closed == 0.0f && f_clear > 0.0f && std::abs(f_clear - f_avatar) < 1e-5f
				   && std::abs(f_avatar - fp.fog_mix * fp.fog_near) < 1e-5f,
		   "fog-factor-clear",
		   "covered=" + Fmt(f_closed) + " within fog_clear=" + Fmt(f_clear) + " at the Avatar=" + Fmt(f_avatar));
	report(f_near > 0.0f && f_near < f_mid && f_mid < f_far && f_far <= fp.fog_mix, "fog-factor-distance",
		   "4 tiles=" + Fmt(f_near) + " 8=" + Fmt(f_mid) + " 30=" + Fmt(f_far));
	report(f_high < f_mid && f_high > 0.0f && std::abs(f_wrap - f_mid) < 1e-4f, "fog-factor-height",
		   "8 tiles at lift 4=" + Fmt(f_high) + " at 0=" + Fmt(f_mid) + " wrapped=" + Fmt(f_wrap));
	// Ground and objects: a crop (2 lifts) keeps most of the ground's fog, the
	// thinning is capped at fog_depth even far up.
	const float f_top = fog_at(8.0f, 60.0f, 1.0f);
	report(f_crop > 0.8f * f_mid && f_crop < f_mid && f_top >= (1.0f - fp.fog_depth) * f_mid - 1e-5f, "fog-factor-objects",
		   "crop=" + Fmt(f_crop) + " ground=" + Fmt(f_mid) + " lift 60=" + Fmt(f_top));
	// The patches: within +- fog_variation, the same at one point, moving with the drift, mean near 1.
	{
		Shaded_light_params np;
		np.fog_variation = 0.5f;
		double lo = 9.0, hi = 0.0, sum = 0.0, moved = 0.0;
		int    n = 0;
		for (int ix = 0; ix < 64; ix++) {
			for (int iy = 0; iy < 64; iy++) {
				const Shaded_point q{static_cast<float>(ix) * 3.7f, static_cast<float>(iy) * 3.7f, 0.0f};
				const float        a = Shaded_fog_patch(np, q);
				np.fog_drift_x       = 2.0f;
				moved += std::abs(Shaded_fog_patch(np, q) - a);
				np.fog_drift_x = 0.0f;
				lo             = std::min(lo, static_cast<double>(a));
				hi             = std::max(hi, static_cast<double>(a));
				sum += a;
				n++;
			}
		}
		const double mean = sum / n;
		report(lo >= 1.0 - 0.5 * 1.4 - 1e-6 && hi <= 1.0 + 0.5 * 1.4 + 1e-6 && lo < 0.9 && hi > 1.1 && std::abs(mean - 1.0) < 0.08
					   && moved / n > 0.005,
			   "fog-patches",
			   "min=" + Fmt(static_cast<float>(lo)) + " max=" + Fmt(static_cast<float>(hi))
					   + " mean=" + Fmt(static_cast<float>(mean)) + " drift change=" + Fmt(static_cast<float>(moved / n)));
	}
	// The flash's grid transmittance in room A, from the point (x, y) of
	// the volume on the ground towards azimuth deg (0 = east, 90 = south)
	// at the flash's elevation, up to the top of the grid.
	auto flash_t = [&vol](float x, float y, float deg) {
		constexpr float    to_rad = 3.14159265f / 180.0f;
		const float        e      = shaded_flash_elevation * to_rad;
		const float        dx     = std::cos(e) * std::cos(deg * to_rad);
		const float        dy     = std::cos(e) * std::sin(deg * to_rad);
		const float        dz     = std::sin(e) / 0.5f;    // Lifts per tile of path (half a tile per lift).
		const Shaded_point p{static_cast<float>(vol.origin_tx) + x, static_cast<float>(vol.origin_ty) + y, 0.0f};
		const float        s = shaded_flash_top / dz;
		return Shaded_cpu::flash_grid_transmittance(vol, p, Shaded_point{p.x + dx * s, p.y + dy * s, p.z + dz * s});
	};
	const float t_open    = flash_t(2.5f, 2.5f, 225.0f);    // North-west, over open ground.
	const float t_roof    = flash_t(8.5f, 8.5f, 90.0f);
	const float t_door    = flash_t(8.5f, 11.5f, 90.0f);     // Under the roof, out through the doorway.
	const float t_back    = flash_t(8.5f, 11.5f, 270.0f);    // The same point, towards the roof.
	const float t_outside = flash_t(8.5f, 13.5f, 90.0f);     // Just outside the doorway.
	report(t_open == 1.0f, "flash-grid-open", "T=" + Fmt(t_open));
	report(t_roof == 0.0f, "flash-grid-under-roof", "T=" + Fmt(t_roof));
	report(t_door == 1.0f && t_back == 0.0f, "flash-grid-through-doorway",
		   "T out=" + Fmt(t_door) + " T back under the roof=" + Fmt(t_back));
	report(t_outside == 1.0f, "flash-grid-outside-doorway", "T=" + Fmt(t_outside));
	// Rain and snow: under cover a drop keeps the surface's level, in the
	// open it takes the scattered light.
	const float p_covered = Shaded_particle_level(0.3f, 0.8f, 0.0f);
	const float p_open    = Shaded_particle_level(0.3f, 0.8f, 1.0f);
	const float p_half    = Shaded_particle_level(0.3f, 0.8f, 0.5f);
	report(p_covered == 0.3f && p_open == 0.8f && std::abs(p_half - 0.55f) < 1e-6f, "particle-level",
		   "covered " + Fmt(p_covered) + " open " + Fmt(p_open) + " half " + Fmt(p_half));
	// The sun's ceilings: a wall 4 lifts high along x = 12, the sun east
	// of it climbing 1 lift a tile.
	{
		Shaded_grid_volume sv;
		sv.origin_tx = 1000;
		sv.origin_ty = 2000;
		sv.resize(24, 24, shaded_grid_lifts);
		for (int y = 0; y < 24; y++) {
			sv.stamp_box(12, y, 0, 12, y, 3, 255, wall);
		}
		sv.stamp_box(3, 3, 6, 3, 3, 8, 80, shaded_cell_canopy | shaded_cell_object);
		sv.rebuild_sky(0, 0, sv.size_x, sv.size_y, shaded_grid_sky_threshold);
		std::vector<float>   solid, canopy;
		std::vector<uint8_t> canopy_op;
		Shaded_cpu::build_sun_ceiling(sv, 1.0f, 0.0f, 1.0f, 40, solid, canopy, canopy_op);
		auto ceil_at = [&](int x, int y) {
			return solid[static_cast<size_t>(y) * 24 + static_cast<size_t>(x)];
		};
		report(std::abs(ceil_at(10, 5) - 2.5f) < 1e-4f && std::abs(ceil_at(8, 5) - 0.5f) < 1e-4f && ceil_at(7, 5) < 0.0f,
			   "sun-ceiling-shadow-length",
			   "x=10: " + Fmt(ceil_at(10, 5)) + " x=8: " + Fmt(ceil_at(8, 5)) + " x=7: " + Fmt(ceil_at(7, 5)));
		report(ceil_at(13, 5) < 0.0f && ceil_at(20, 5) < 0.0f, "sun-ceiling-sunward-clear",
			   "x=13: " + Fmt(ceil_at(13, 5)) + " x=20: " + Fmt(ceil_at(20, 5)));
		// A canopy of 80 opacity over (3, 3), lifts 6-8 (top 9): its shadow
		// is 2 tiles west of it at 9 - 2.5 + ... lifts, carrying its opacity.
		const size_t c0 = static_cast<size_t>(3) * 24 + 1;
		report(canopy_op[c0] == 80 && canopy[c0] > 5.0f && canopy[static_cast<size_t>(3) * 24 + 20] < 0.0f, "sun-canopy-ceiling",
			   "x=1: " + Fmt(canopy[c0]) + " op " + std::to_string(canopy_op[c0]));
		// A shadowed point is dark, a point above the ceiling or sunward of
		// the wall lit.
		Shaded_weather_set ss;
		ss.grid          = &sv;
		ss.open_w        = 24;
		ss.open_h        = 24;
		ss.open_tx       = 1000;
		ss.open_ty       = 2000;
		ss.sun_on        = true;
		ss.sun_ceiling   = solid;
		ss.sun_canopy    = canopy;
		ss.sun_canopy_op = canopy_op;
		Shaded_light_params sp;
		sp.sun_active = 1;
		sp.sun_k      = 1.0f;
		sp.sun_fade   = 1.0f;
		sp.sun_x      = 0.6f;
		sp.sun_y      = 0.0f;
		sp.sun_z      = 0.8f / sp.tiles_per_lift;
		sp.sun_slope  = 1.0f;
		const Shaded_normalf up2{0.0f, 0.0f, 1.0f};
		auto                 term = [&](float x, float y, float z) {
            return Shaded_sun_term(sp, ss, Shaded_point{1000.0f + x, 2000.0f + y, z}, up2, 1.0f).level;
		};
		const float lit_ground = term(18.5f, 5.5f, 0.0f);
		const float shaded     = term(10.5f, 5.5f, 0.0f);
		const float high       = term(10.5f, 5.5f, 6.0f);
		report(lit_ground > 0.999f && shaded < 1.0f - 0.9f * sp.sun_shade && high > 0.999f, "sun-term-shadow",
			   "lit " + Fmt(lit_ground) + " shaded " + Fmt(shaded) + " above " + Fmt(high));
		sp.sun_k = 0.0f;
		report(term(10.5f, 5.5f, 0.0f) == 1.0f, "sun-term-fog-off", "level " + Fmt(term(10.5f, 5.5f, 0.0f)));
	}
	// The moon's term: the sun's trace with the moon's parameters (sun_shade, sun_k, sun_fade and sun_indoor 1, no beams): 1
	// on open ground, 0 in a wall's shadow and under a roof.
	{
		Shaded_grid_volume mv;
		mv.origin_tx = 1000;
		mv.origin_ty = 2000;
		mv.resize(24, 24, shaded_grid_lifts);
		for (int y = 12; y < 24; y++) {
			mv.stamp_box(12, y, 0, 12, y, 3, 255, wall);    // A wall along x = 12 for y >= 12.
		}
		for (int i = 2; i <= 9; i++) {
			mv.stamp_box(i, 2, 0, i, 2, 4, 255, wall);
			mv.stamp_box(i, 9, 0, i, 9, 4, 255, wall);
			mv.stamp_box(2, i, 0, 2, i, 4, 255, wall);
			mv.stamp_box(9, i, 0, 9, i, 4, 255, wall);
		}
		mv.stamp_box(3, 3, 5, 8, 8, 5, 255, wall | shaded_cell_roof);
		mv.rebuild_sky(0, 0, mv.size_x, mv.size_y, shaded_grid_sky_threshold);
		Shaded_weather_set ms;
		ms.grid     = &mv;
		ms.open_w   = 24;
		ms.open_h   = 24;
		ms.open_tx  = 1000;
		ms.open_ty  = 2000;
		ms.sun_on   = true;
		ms.sun_fast = false;
		Shaded_cpu::build_sun_ceiling(mv, 1.0f, 0.0f, 1.0f, 40, ms.sun_ceiling, ms.sun_canopy, ms.sun_canopy_op);
		Shaded_light_params mp;
		mp.sun_active = 1;
		mp.sun_shade  = 1.0f;
		mp.sun_k      = 1.0f;
		mp.sun_fade   = 1.0f;
		mp.sun_indoor = 1.0f;
		mp.sun_beams  = 0.0f;
		mp.sun_x      = 0.6f;
		mp.sun_y      = 0.0f;
		mp.sun_z      = 0.8f / mp.tiles_per_lift;
		mp.sun_slope  = 1.0f;
		const Shaded_normalf up2{0.0f, 0.0f, 1.0f};
		auto                 term = [&](float x, float y, float z) {
            return Shaded_sun_term(mp, ms, Shaded_point{1000.0f + x, 2000.0f + y, z}, up2, 1.0f).level;
		};
		const float open   = term(18.5f, 16.5f, 0.0f);    // Moonward of the wall.
		const float shadow = term(10.5f, 16.5f, 0.0f);    // In the wall's shadow.
		const float roofed = term(5.5f, 5.5f, 0.0f);      // Inside the roofed room.
		report(open > 0.999f, "moon-term-open", "level " + Fmt(open));
		report(shadow < 0.05f, "moon-term-wall-shadow", "level " + Fmt(shadow));
		report(roofed < 0.001f, "moon-term-under-roof", "level " + Fmt(roofed));
	}
	// The daylight map: a room with a doorway, and one with a window.
	{
		Shaded_grid_volume dv;
		dv.origin_tx = 1000;
		dv.origin_ty = 2000;
		dv.resize(24, 24, shaded_grid_lifts);
		auto walls = [&dv](int lo, int hi) {
			for (int i = lo; i <= hi; i++) {
				dv.stamp_box(i, lo, 0, i, lo, 4, 255, wall);
				dv.stamp_box(i, hi, 0, i, hi, 4, 255, wall);
				dv.stamp_box(lo, i, 0, lo, i, 4, 255, wall);
				dv.stamp_box(hi, i, 0, hi, i, 4, 255, wall);
			}
			dv.stamp_box(lo + 1, lo + 1, 5, hi - 1, hi - 1, 5, 255, wall | shaded_cell_roof);
		};
		walls(2, 9);      // Doorway at (5, 9).
		walls(13, 20);    // Window at (16, 13), lifts 2-3.
		for (int z = 0; z <= 4; z++) {
			dv.cells[dv.index(5, 9, z)]     = 0;
			dv.cells[dv.index(5, 9, z) + 1] = 0;
		}
		for (int z = 2; z <= 3; z++) {
			dv.cells[dv.index(16, 13, z)]     = 0;
			dv.cells[dv.index(16, 13, z) + 1] = 0;
		}
		dv.rebuild_sky(0, 0, dv.size_x, dv.size_y, shaded_grid_sky_threshold);
		std::vector<uint8_t> day;
		Shaded_cpu::build_day_open(dv, 5.0f, 2.0f, day);
		auto d = [&](int x, int y) {
			return static_cast<int>(day[static_cast<size_t>(y) * 24 + static_cast<size_t>(x)]);
		};
		report(d(0, 0) == 255 && d(5, 8) > 150 && d(5, 5) > 0 && d(5, 5) < d(5, 8) && d(3, 3) == 0, "day-open-doorway",
			   "door " + std::to_string(d(5, 9)) + " 1 in " + std::to_string(d(5, 8)) + " 4 in " + std::to_string(d(5, 5))
					   + " far corner " + std::to_string(d(3, 3)));
		report(d(16, 14) > 0 && d(16, 14) < d(5, 8) && d(16, 18) == 0 && d(19, 14) == 0, "day-open-window",
			   "behind the window " + std::to_string(d(16, 14)) + " far " + std::to_string(d(16, 18)) + " beside "
					   + std::to_string(d(19, 14)));
		// A wall without an opening lets nothing in.
		report(d(14, 14) == 0 && d(16, 14) > 0, "day-open-no-wall-leak", "beside the window " + std::to_string(d(14, 14)));
	}
	if (day768 && lightning768) {
		std::vector<uint8_t> table(shaded_flash_table_size);
		Shaded_cpu::build_flash_table(day768, lightning768, table.data());
		bool identity = true;
		for (int k = 0; k < shaded_flash_rows; k++) {
			for (int i = 0; i < 256; i++) {
				const bool kept = k == 0 || i == 0 || i > shaded_last_lit_index;
				identity        = identity && (!kept || table[static_cast<size_t>(k) * 256 + static_cast<size_t>(i)] == i);
			}
		}
		// Row 7 is about as bright as LIGHTNING (relative to DAY).
		auto luma = [](const uint8_t* pal, int i) {
			return Shaded_luminance(pal[3 * i], pal[3 * i + 1], pal[3 * i + 2]);
		};
		double y_day = 0.0, y_row7 = 0.0, y_lightning = 0.0;
		for (int i = 1; i <= shaded_last_lit_index; i++) {
			y_day += luma(day768, i);
			y_row7 += luma(day768, table[7 * 256 + i]);
			y_lightning += luma(lightning768, i);
		}
		report(identity, "flash-table-identity", "row 0, index 0 and cycling colours unchanged");
		report(y_row7 >= y_day && std::abs(y_row7 - y_lightning) <= 0.15 * y_lightning, "flash-table-brightens",
			   "mean Y day " + Fmt(y_day / shaded_last_lit_index / 63.0, 1) + " row 7 "
					   + Fmt(y_row7 / shaded_last_lit_index / 63.0, 1) + " lightning "
					   + Fmt(y_lightning / shaded_last_lit_index / 63.0, 1));
	}
	if (day768 && fog768) {
		std::vector<uint8_t> table(shaded_fog_table_size);
		float                mix = 0.0f;
		float                colour[3];
		Shaded_cpu::build_fog_tables(day768, fog768, mix, colour, table.data());
		bool identity = true;
		for (int code = 0; code < shaded_fog_rows; code++) {
			for (int i = 0; i < 256; i++) {
				const bool kept = (code & 7) == 0 || i == 0 || i > shaded_last_lit_index;
				identity        = identity && (!kept || table[static_cast<size_t>(code) * 256 + static_cast<size_t>(i)] == i);
			}
		}
		report(identity, "fog-table-identity", "rows fk=0, index 0 and cycling colours unchanged");
		// The far fog on the ground (fk = round(8 w), full light) against
		// FOG: the mix itself (before matching), the table's DAY colours,
		// and the best DAY can do (each FOG colour's own nearest DAY colour;
		// FOG's pale greys are not in DAY, so the table cannot beat it).
		const int fk     = std::clamp(static_cast<int>(std::lround(8.0f * mix)), 1, 7);
		const int code   = fk + 8 * 7;
		auto      lab_of = [](const uint8_t* pal, int i, float lab[3]) {
            Shaded_cpu::colour_lab(pal[3 * i], pal[3 * i + 1], pal[3 * i + 2], lab);
		};
		auto dist = [](const float a[3], const float b[3]) {
			return std::sqrt((a[0] - b[0]) * (a[0] - b[0]) + (a[1] - b[1]) * (a[1] - b[1]) + (a[2] - b[2]) * (a[2] - b[2]));
		};
		float day_lab[shaded_last_lit_index + 1][3] = {};
		for (int i = 1; i <= shaded_last_lit_index; i++) {
			lab_of(day768, i, day_lab[i]);
		}
		double de_mix = 0.0, de_table = 0.0, de_best = 0.0;
		for (int i = 1; i <= shaded_last_lit_index; i++) {
			float want[3], mixed[3];
			lab_of(fog768, i, want);
			int m[3];
			for (int c = 0; c < 3; c++) {
				const float amount = static_cast<float>(fk) / 8.0f;
				m[c] = static_cast<int>(std::lround(static_cast<float>(day768[3 * i + c]) * (1.0f - amount) + colour[c] * amount));
			}
			Shaded_cpu::colour_lab(m[0], m[1], m[2], mixed);
			de_mix += dist(mixed, want);
			de_table += dist(day_lab[table[static_cast<size_t>(code) * 256 + static_cast<size_t>(i)]], want);
			de_best += dist(day_lab[Nearest_fog_colour(day_lab, want)], want);
		}
		de_mix /= shaded_last_lit_index;
		de_table /= shaded_last_lit_index;
		de_best /= shaded_last_lit_index;
		report(de_mix < 6.0 && de_table < de_best + 1.0, "fog-table-fits-fog",
			   "mean dE mix " + Fmt(de_mix, 2) + " table " + Fmt(de_table, 2) + " (FOG to nearest DAY " + Fmt(de_best, 2)
					   + ") row fk " + std::to_string(fk) + " fl 7, mix " + Fmt(mix) + " colour " + Fmt(colour[0], 1) + ","
					   + Fmt(colour[1], 1) + "," + Fmt(colour[2], 1));
	}
	std::cout << "SHADED-WEATHER: self-test " << passed << " passed, " << failures << " failed" << std::endl;
	return failures;
}
