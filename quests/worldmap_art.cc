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

void compose_fog_soft(
		const uint8_t* graded, int w, int h, int border, const World_store& store, int map, Art_style style, const Art_palette& pal,
		uint8_t classic_fog, int ss, std::vector<uint8_t>& out) {
	ss = std::max(ss, 1);
	out.assign(size_t(std::max(w, 0)) * size_t(std::max(h, 0)) * size_t(ss) * size_t(ss), classic_fog);
	const int span  = w - 2 * border;
	const int spany = h - 2 * border;
	if (!graded || w <= 0 || h <= 0 || span <= 0 || spany <= 0) {
		return;
	}
	// Revealed mask per picture pixel (255 or 0), the same pixel to chunk mapping as compose_fog.
	std::vector<uint8_t> mask(size_t(w) * size_t(h));
	for (int y = 0; y < h; y++) {
		const int ty = std::clamp((y - border) * World_store::tiles_per_side / spany, 0, World_store::tiles_per_side - 1);
		for (int x = 0; x < w; x++) {
			const int tx = std::clamp((x - border) * World_store::tiles_per_side / span, 0, World_store::tiles_per_side - 1);
			mask[size_t(y) * w + x]
					= store.revealed(map, tx / World_store::tiles_per_chunk, ty / World_store::tiles_per_chunk) ? 255 : 0;
		}
	}
	// Blur: 3x3 box, then once more (a small tent), so the ramp is about two pixels wide.
	std::vector<uint8_t> blur(mask);
	std::vector<uint8_t> tmp(mask.size());
	for (int pass = 0; pass < 2; pass++) {
		for (int y = 0; y < h; y++) {
			for (int x = 0; x < w; x++) {
				int sum = 0;
				for (int dy = -1; dy <= 1; dy++) {
					for (int dx = -1; dx <= 1; dx++) {
						sum += blur[size_t(std::clamp(y + dy, 0, h - 1)) * w + size_t(std::clamp(x + dx, 0, w - 1))];
					}
				}
				tmp[size_t(y) * w + x] = uint8_t(sum / 9);
			}
		}
		blur.swap(tmp);
	}
	const int W = w * ss;
	const int H = h * ss;
	for (int Y = 0; Y < H; Y++) {
		// Bilinear position in 8.8 fixed point, centres aligned.
		const int sy = std::clamp(((2 * Y + 1) * 256) / (2 * ss) - 128, 0, (h - 1) * 256);
		const int y0 = sy >> 8;
		const int y1 = std::min(y0 + 1, h - 1);
		const int fy = sy & 255;
		const int py = Y / ss;
		for (int X = 0; X < W; X++) {
			const int px = X / ss;
			uint8_t&  o  = out[size_t(Y) * W + X];
			if (!mask[size_t(py) * w + px]) {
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
				const int cloud = (value_noise(X, Y, 24 * ss / 3 + 1, 1) * 2 + value_noise(X, Y, 9 * ss / 3 + 1, 2)) / 3;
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
			if (mask[size_t(py) * w + px]) {
				const int sx = std::clamp(((2 * X + 1) * 256) / (2 * ss) - 128, 0, (w - 1) * 256);
				const int x0 = sx >> 8;
				const int x1 = std::min(x0 + 1, w - 1);
				const int fx = sx & 255;
				const int a  = blur[size_t(y0) * w + x0] * (256 - fx) + blur[size_t(y0) * w + x1] * fx;
				const int b  = blur[size_t(y1) * w + x0] * (256 - fx) + blur[size_t(y1) * w + x1] * fx;
				alpha        = ((a >> 8) * (256 - fy) + (b >> 8) * fy) >> 8;
			}
			const uint8_t land = graded[size_t(py) * w + px];
			if (alpha >= 250 && mask[size_t(py) * w + px]) {
				o = land;
				continue;
			}
			if (!mask[size_t(py) * w + px]) {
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
