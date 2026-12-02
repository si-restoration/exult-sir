/*
Copyright (C) 2026 The Exult Team
This program is free software; you can redistribute it and/or
modify it under the terms of the GNU General Public License
as published by the Free Software Foundation; either version 2
of the License, or (at your option) any later version.
This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.
You should have received a copy of the GNU General Public License
along with this program; if not, write to the Free Software
Foundation, Inc., 59 Temple Place - Suite 330, Boston, MA  02111-1307, USA.
*/
#include "worldmap_art.h"

#include "worldmap_store.h"

#include <algorithm>

namespace {
	struct Stop {
		int      at;    // Luminance 0-255.
		uint32_t rgb;
	};

	// Ramps (assumed, James to confirm): cool blue-grey for Modern, brown and gold parchment for Enhanced.
	constexpr Stop modern_ramp[] = {
			{  0, 0x0f1b28},
            { 90, 0x2f4a62},
            {170, 0x7896ae},
            {255, 0xdbe8f1}
    };
	constexpr Stop enhanced_ramp[] = {
			{  0, 0x2e1f0f},
            { 90, 0x6e4f26},
            {170, 0xb8924f},
            {255, 0xefdcaa}
    };
	constexpr uint32_t modern_mist   = 0xc4d3df;
	constexpr uint32_t enhanced_page = 0xe3d3aa;

	int channel(uint32_t c, int shift) {
		return int((c >> shift) & 0xff);
	}

	uint32_t ramp_colour(const Stop* ramp, int n, int lum) {
		lum = std::clamp(lum, 0, 255);
		for (int i = 1; i < n; i++) {
			if (lum <= ramp[i].at) {
				const int span = ramp[i].at - ramp[i - 1].at;
				const int t    = lum - ramp[i - 1].at;
				auto      mix  = [&](int shift) {
                    const int a = channel(ramp[i - 1].rgb, shift);
                    const int b = channel(ramp[i].rgb, shift);
                    return uint32_t(a + (b - a) * t / span) << shift;
				};
				return mix(16) | mix(8) | mix(0);
			}
		}
		return ramp[n - 1].rgb;
	}

	// Deterministic hash noise 0-255 from a lattice point.
	int hash2(int x, int y, int seed) {
		uint32_t h = uint32_t(x) * 374761393u + uint32_t(y) * 668265263u + uint32_t(seed) * 2246822519u;
		h          = (h ^ (h >> 13)) * 1274126177u;
		return int((h ^ (h >> 16)) & 0xff);
	}

	// Smooth value noise 0-255 at (x, y) with lattice spacing 'cell'.
	int value_noise(int x, int y, int cell, int seed) {
		const int gx = x / cell;
		const int gy = y / cell;
		const int fx = (x % cell) * 256 / cell;
		const int fy = (y % cell) * 256 / cell;
		const int a  = hash2(gx, gy, seed);
		const int b  = hash2(gx + 1, gy, seed);
		const int c  = hash2(gx, gy + 1, seed);
		const int d  = hash2(gx + 1, gy + 1, seed);
		const int t  = a + (b - a) * fx / 256;
		const int u  = c + (d - c) * fx / 256;
		return t + (u - t) * fy / 256;
	}

	constexpr int bayer4[4][4] = {
			{ 0,  8,  2, 10},
            {12,  4, 14,  6},
            { 3, 11,  1,  9},
            {15,  7, 13,  5}
    };

	int luminance(uint32_t c) {
		return (channel(c, 16) * 77 + channel(c, 8) * 150 + channel(c, 0) * 29) >> 8;
	}

	int clamp8(int v) {
		return std::clamp(v, 0, 255);
	}
}    // namespace

uint8_t Art_palette::nearest(int r, int g, int b) const {
	if (cells.empty()) {
		cells.assign(32 * 32 * 32, -1);
	}
	r                 = clamp8(r);
	g                 = clamp8(g);
	b                 = clamp8(b);
	const size_t cell = size_t(r >> 3) * 1024 + size_t(g >> 3) * 32 + size_t(b >> 3);
	if (cells[cell] >= 0) {
		return uint8_t(cells[cell]);
	}
	// Match the middle of the 8x8x8 cell, with the weights Mui_theme::nearest_index uses.
	const int wr   = (r & ~7) | 4;
	const int wg   = (g & ~7) | 4;
	const int wb   = (b & ~7) | 4;
	long      best = -1;
	int       idx  = 0;
	for (int i = 0; i < usable; i++) {
		const long dr = channel(rgb[i], 16) - wr;
		const long dg = channel(rgb[i], 8) - wg;
		const long db = channel(rgb[i], 0) - wb;
		const long d  = 3 * dr * dr + 4 * dg * dg + 2 * db * db;
		if (best < 0 || d < best) {
			best = d;
			idx  = i;
		}
	}
	cells[cell] = int16_t(idx);
	return uint8_t(idx);
}

void grade_backdrop(const uint8_t* pix, int w, int h, const Art_palette& pal, Art_style style, std::vector<uint8_t>& out) {
	out.assign(size_t(std::max(w, 0)) * size_t(std::max(h, 0)), 0);
	if (!pix || w <= 0 || h <= 0) {
		return;
	}
	if (style == Art_style::classic) {
		std::copy(pix, pix + out.size(), out.begin());
		return;
	}
	// Luminance per picture pixel (palette index to RGB to grey).
	int lum_of[256];
	for (int i = 0; i < 256; i++) {
		lum_of[i] = luminance(pal.rgb[i]);
	}
	auto lum_at = [&](int x, int y) {
		x = std::clamp(x, 0, w - 1);
		y = std::clamp(y, 0, h - 1);
		return lum_of[pix[size_t(y) * w + x]];
	};
	const bool modern = style == Art_style::modern;
	for (int y = 0; y < h; y++) {
		for (int x = 0; x < w; x++) {
			const uint8_t src = pix[size_t(y) * w + x];
			if (src == 255) {
				out[size_t(y) * w + x] = 255;
				continue;
			}
			int lum = lum_of[src];
			if (modern) {
				// Relief: light from the north west, luminance read as height.
				lum += (lum_at(x - 1, y - 1) - lum_at(x + 1, y + 1)) * 3 / 2;
			} else {
				// Paper grain.
				lum += (hash2(x, y, 7) - 128) / 12;
			}
			const uint32_t c       = modern ? ramp_colour(modern_ramp, 4, lum) : ramp_colour(enhanced_ramp, 4, lum);
			out[size_t(y) * w + x] = pal.nearest(c);
		}
	}
}

void grade_backdrop_rgb(const uint32_t* rgb, int w, int h, const Art_palette& pal, Art_style style, std::vector<uint8_t>& out) {
	out.assign(size_t(std::max(w, 0)) * size_t(std::max(h, 0)), 0);
	if (!rgb || w <= 0 || h <= 0) {
		return;
	}
	std::vector<int> lum(out.size());
	for (size_t i = 0; i < lum.size(); i++) {
		lum[i] = luminance(rgb[i] & 0x00ffffffu);
	}
	auto lum_at = [&](int x, int y) {
		return lum[size_t(std::clamp(y, 0, h - 1)) * w + size_t(std::clamp(x, 0, w - 1))];
	};
	const bool modern = style == Art_style::modern;
	// How much of the picture's own colour stays: Modern keeps most (it is already blue and green, only
	// cooler and cleaner); Enhanced keeps a trace so sea and land still differ on the parchment.
	const int keep = style == Art_style::classic ? 256 : modern ? 190 : 110;
	for (int y = 0; y < h; y++) {
		for (int x = 0; x < w; x++) {
			const uint32_t src = rgb[size_t(y) * w + x];
			if (src >> 24) {
				out[size_t(y) * w + x] = 255;    // Transparent (outside the painted frame).
				continue;
			}
			int l = lum[size_t(y) * w + x];
			if (style == Art_style::modern) {
				// Relief: light from the north west, luminance read as height; slightly more contrast.
				l += (lum_at(x - 2, y - 2) - lum_at(x + 2, y + 2)) / 3;
				l = 128 + (l - 128) * 9 / 8;
			} else if (style == Art_style::enhanced) {
				l += (hash2(x, y, 7) - 128) / 12;    // Paper grain.
			}
			uint32_t c = src;
			if (style != Art_style::classic) {
				const uint32_t g   = modern ? ramp_colour(modern_ramp, 4, l) : ramp_colour(enhanced_ramp, 4, l);
				auto           mix = [&](int shift) {
                    return uint32_t(clamp8((channel(src, shift) * keep + channel(g, shift) * (256 - keep)) >> 8)) << shift;
				};
				c = mix(16) | mix(8) | mix(0);
			}
			const int bias = (bayer4[y & 3][x & 3] - 8);
			out[size_t(y) * w + x]
					= pal.nearest(clamp8(channel(c, 16) + bias), clamp8(channel(c, 8) + bias), clamp8(channel(c, 0) + bias));
		}
	}
}

void compose_fog_soft(
		const uint8_t* graded, int w, int h, const World_geo& geo, const World_store& store, int map, Art_style style,
		const Art_palette& pal, uint8_t classic_fog, int ss, int blur_r, std::vector<uint8_t>& out) {
	ss = std::max(ss, 1);
	out.assign(size_t(std::max(w, 0)) * size_t(std::max(h, 0)) * size_t(ss) * size_t(ss), classic_fog);
	compose_fog_soft_rect(graded, w, h, geo, store, map, style, pal, classic_fog, ss, blur_r, 0, 0, w, h, out);
}

void compose_fog_soft_rect(
		const uint8_t* graded, int w, int h, const World_geo& geo, const World_store& store, int map, Art_style style,
		const Art_palette& pal, uint8_t classic_fog, int ss, int blur_r, int rx, int ry, int rw, int rh,
		std::vector<uint8_t>& out) {
	ss     = std::max(ss, 1);
	blur_r = std::max(blur_r, 1);
	if (!graded || w <= 0 || h <= 0 || out.size() != size_t(w) * size_t(h) * size_t(ss) * size_t(ss)) {
		return;
	}
	const int qx0 = std::clamp(rx, 0, w);
	const int qy0 = std::clamp(ry, 0, h);
	const int qx1 = std::clamp(rx + rw, 0, w);
	const int qy1 = std::clamp(ry + rh, 0, h);
	if (qx0 >= qx1 || qy0 >= qy1) {
		return;
	}
	// The window the mask and blur need round the rectangle: two box passes reach 2 * blur_r, the bilinear
	// read one more. Where the window meets the picture's edge the result is the whole picture's.
	const int m   = 2 * blur_r + 2;
	const int wx0 = std::max(0, qx0 - m);
	const int wy0 = std::max(0, qy0 - m);
	const int wx1 = std::min(w, qx1 + m);
	const int wy1 = std::min(h, qy1 + m);
	const int ww  = wx1 - wx0;
	const int wh  = wy1 - wy0;
	// Revealed per chunk. A chunk in a margin block is never recorded, and the picture there is only sea or
	// painted land with nothing of the block in it: it shows once an overworld chunk within 'spill' chunks of it
	// is revealed, so the coast clears with its neighbours and the margins never stay fogged by themselves.
	constexpr int        side  = World_store::chunks_per_side;
	constexpr int        spill = 3;
	std::vector<uint8_t> seen(size_t(side) * side, 0);
	for (int cy = 0; cy < side; cy++) {
		for (int cx = 0; cx < side; cx++) {
			bool on = store.revealed(map, cx, cy);
			if (!on && geo.valid() && geo.in_block(cx, cy)) {
				for (int dy = -spill; dy <= spill && !on; dy++) {
					for (int dx = -spill; dx <= spill && !on; dx++) {
						const int nx = cx + dx;
						const int ny = cy + dy;
						on = nx >= 0 && ny >= 0 && nx < side && ny < side && !geo.in_block(nx, ny) && store.revealed(map, nx, ny);
					}
				}
			}
			seen[size_t(cy) * side + cx] = on ? 1 : 0;
		}
	}
	// Revealed mask per picture pixel (255 or 0). The painted frame and decoration (banner, compass) always
	// show; every other pixel takes its chunk (beyond the world's edge, the nearest chunk).
	std::vector<uint8_t> mask(size_t(ww) * size_t(wh));
	for (int y = wy0; y < wy1; y++) {
		for (int x = wx0; x < wx1; x++) {
			int  cx    = 0;
			int  cy    = 0;
			bool shown = false;
			if (geo.valid()) {
				int tx = 0;
				int ty = 0;
				geo.to_tile(float(x) + 0.5f, float(y) + 0.5f, w, h, tx, ty);
				shown = !geo.in_world_pixel(x, y, w, h) || geo.in_decor(x, y, w, h);
				cx    = std::clamp(tx, 0, World_store::tiles_per_side - 1) / World_store::tiles_per_chunk;
				cy    = std::clamp(ty, 0, World_store::tiles_per_side - 1) / World_store::tiles_per_chunk;
			} else {
				// No calibration: the cheat map's layout (legacy_border pixels round the world).
				const int b     = geo.legacy_border;
				const int span  = std::max(1, w - 2 * b);
				const int spany = std::max(1, h - 2 * b);
				cx              = std::clamp((x - b) * World_store::tiles_per_side / span, 0, World_store::tiles_per_side - 1)
					 / World_store::tiles_per_chunk;
				cy = std::clamp((y - b) * World_store::tiles_per_side / spany, 0, World_store::tiles_per_side - 1)
					 / World_store::tiles_per_chunk;
			}
			mask[size_t(y - wy0) * ww + (x - wx0)] = shown || seen[size_t(cy) * side + cx] ? 255 : 0;
		}
	}
	// Blur: a box of radius blur_r, twice (a small tent), each pass in two directions (window coordinates).
	std::vector<uint8_t> blur(mask);
	std::vector<uint8_t> tmp(mask.size());
	const int            taps = 2 * blur_r + 1;
	for (int pass = 0; pass < 2; pass++) {
		for (int y = 0; y < wh; y++) {
			for (int x = 0; x < ww; x++) {
				int sum = 0;
				for (int d = -blur_r; d <= blur_r; d++) {
					sum += blur[size_t(y) * ww + size_t(std::clamp(x + d, 0, ww - 1))];
				}
				tmp[size_t(y) * ww + x] = uint8_t(sum / taps);
			}
		}
		for (int y = 0; y < wh; y++) {
			for (int x = 0; x < ww; x++) {
				int sum = 0;
				for (int d = -blur_r; d <= blur_r; d++) {
					sum += tmp[size_t(std::clamp(y + d, 0, wh - 1)) * ww + x];
				}
				blur[size_t(y) * ww + x] = uint8_t(sum / taps);
			}
		}
	}
	auto mask_at = [&](int x, int y) {
		return mask[size_t(y - wy0) * ww + (x - wx0)];
	};
	auto blur_at = [&](int x, int y) {
		return int(blur[size_t(y - wy0) * ww + (x - wx0)]);
	};
	// Noise lattice spacing follows the picture's resolution (the original was tuned for 603 pixels across).
	const int unit = std::max(1, w * ss / 201);
	const int W    = w * ss;
	for (int Y = qy0 * ss; Y < qy1 * ss; Y++) {
		// Bilinear position in 8.8 fixed point, centres aligned.
		const int sy = std::clamp(((2 * Y + 1) * 256) / (2 * ss) - 128, 0, (h - 1) * 256);
		const int y0 = sy >> 8;
		const int y1 = std::min(y0 + 1, h - 1);
		const int fy = sy & 255;
		const int py = Y / ss;
		for (int X = qx0 * ss; X < qx1 * ss; X++) {
			const int px = X / ss;
			uint8_t&  o  = out[size_t(Y) * W + X];
			if (!mask_at(px, py)) {
				// Fog only: nothing of the backdrop is read.
				if (style == Art_style::classic) {
					o = classic_fog;
					continue;
				}
			}
			// Fog colour at this output pixel.
			uint32_t fog = 0;
			if (style == Art_style::modern) {
				// Pale mist: two octaves of cloud.
				const int cloud = (value_noise(X, Y, 8 * unit + 1, 1) * 2 + value_noise(X, Y, 3 * unit + 1, 2)) / 3;
				const int d     = (cloud - 128) / 6;
				fog = (uint32_t(clamp8(channel(modern_mist, 16) + d)) << 16) | (uint32_t(clamp8(channel(modern_mist, 8) + d)) << 8)
					  | uint32_t(clamp8(channel(modern_mist, 0) + d));
			} else if (style == Art_style::enhanced) {
				// Blank parchment: fine grain, no pattern.
				const int d = (hash2(X, Y, 3) - 128) / 22;
				fog         = (uint32_t(clamp8(channel(enhanced_page, 16) + d)) << 16)
					  | (uint32_t(clamp8(channel(enhanced_page, 8) + d)) << 8) | uint32_t(clamp8(channel(enhanced_page, 0) + d));
			}
			int alpha = 0;    // 0 = all fog, 255 = all land.
			if (mask_at(px, py)) {
				const int sx = std::clamp(((2 * X + 1) * 256) / (2 * ss) - 128, 0, (w - 1) * 256);
				const int x0 = sx >> 8;
				const int x1 = std::min(x0 + 1, w - 1);
				const int fx = sx & 255;
				const int a  = blur_at(x0, y0) * (256 - fx) + blur_at(x1, y0) * fx;
				const int b  = blur_at(x0, y1) * (256 - fx) + blur_at(x1, y1) * fx;
				alpha        = ((a >> 8) * (256 - fy) + (b >> 8) * fy) >> 8;
			}
			const uint8_t land = graded[size_t(py) * w + px];
			if ((alpha >= 250 || land == 255) && mask_at(px, py)) {
				o = land;
				continue;
			}
			if (!mask_at(px, py)) {
				o = pal.nearest(fog);
				continue;
			}
			const uint32_t lc = land == 255 ? fog : pal.rgb[land];
			if (style == Art_style::classic) {
				fog = pal.rgb[classic_fog];
			}
			// Mix, then add an ordered-dither bias so the 8-bit palette shows the ramp as a pattern.
			const int bias = (bayer4[Y & 3][X & 3] - 8) * 2;
			auto      mix  = [&](int shift) {
                return clamp8((channel(fog, shift) * (255 - alpha) + channel(lc, shift) * alpha) / 255 + bias);
			};
			o = pal.nearest(mix(16), mix(8), mix(0));
		}
	}
}

void minify_8(const uint8_t* src, int sw, int sh, int pitch, int dw, int dh, const Art_palette& pal, std::vector<uint8_t>& out) {
	out.assign(size_t(std::max(dw, 0)) * size_t(std::max(dh, 0)), 0);
	if (!src || sw <= 0 || sh <= 0 || dw <= 0 || dh <= 0) {
		return;
	}
	for (int y = 0; y < dh; y++) {
		const int y0 = int(int64_t(y) * sh / dh);
		const int y1 = std::clamp(int(int64_t(y + 1) * sh / dh), y0 + 1, sh);
		for (int x = 0; x < dw; x++) {
			const int x0 = int(int64_t(x) * sw / dw);
			const int x1 = std::clamp(int(int64_t(x + 1) * sw / dw), x0 + 1, sw);
			int       r  = 0;
			int       g  = 0;
			int       b  = 0;
			int       n  = 0;
			for (int yy = y0; yy < y1; yy++) {
				for (int xx = x0; xx < x1; xx++) {
					const uint8_t i = src[size_t(yy) * pitch + xx];
					if (i == 255) {
						continue;    // Transparent: not averaged in.
					}
					n++;
					const uint32_t c = pal.rgb[i];
					r += channel(c, 16);
					g += channel(c, 8);
					b += channel(c, 0);
				}
			}
			out[size_t(y) * dw + x] = n ? pal.nearest(r / n, g / n, b / n) : uint8_t(255);
		}
	}
}
