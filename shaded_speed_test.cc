/*
 *  shaded_speed_test.cc - Unit tests for the shortcuts of the shaded light speed pass: each must give exactly what the plain
 *  code gives (a box row recorded in runs against the per-pixel classification, the cloud cover through the cloud cells
 *  against the loop over every cloud).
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

#include <cstdlib>
#include <cstring>
#include <iostream>
#include <random>
static int failures = 0;
#define CHECK(cond)                                                                       \
	do {                                                                                  \
		if (!(cond)) {                                                                    \
			std::cerr << __FILE__ << ':' << __LINE__ << ": CHECK failed: " #cond << '\n'; \
			++failures;                                                                   \
		}                                                                                 \
	} while (0)

// Box rows: every size, row and start, against Shaded_classify_box per pixel.
static void Test_box_row() {
	std::mt19937 rng(7);
	long         rows = 0;
	for (int xpx = 8; xpx <= 32; xpx += 8) {
		for (int ypx = 8; ypx <= 32; ypx += 8) {
			for (int hpx = 0; hpx <= 24; hpx += (hpx < 8 ? 4 : 8)) {
				for (int v = -80; v <= 12; v++) {
					for (int trial = 0; trial < 6; trial++) {
						const int u0   = static_cast<int>(rng() % 121) - 90;
						const int n    = 1 + static_cast<int>(rng() % 40);
						const int base = trial == 0 ? 65500 : static_cast<int>(rng() % 400);
						uint16_t  height[64], ids[64];
						uint8_t   facing[64];
						std::memset(height, 0xee, sizeof(height));
						std::memset(facing, 0xee, sizeof(facing));
						std::memset(ids, 0xee, sizeof(ids));
						Shaded_record_box_row(u0, n, v, xpx, ypx, hpx, base, 77, height, facing, ids);
						bool same = true;
						for (int i = 0; i < n; i++) {
							const Shaded_box_hit hit = Shaded_classify_box(u0 + i, v, xpx, ypx, hpx);
							const int            h   = std::min(base + hit.dz_px * (shaded_height_units_per_lift / 4), 0xffff);
							same                     = same && height[i] == h && facing[i] == hit.facing && ids[i] == 77;
						}
						// Nothing written outside the row.
						same = same && height[n] == 0xeeee && facing[n] == 0xee && ids[n] == 0xeeee;
						if (!same) {
							std::cerr << "box row differs: xpx " << xpx << " ypx " << ypx << " hpx " << hpx << " v " << v << " u0 "
									  << u0 << " n " << n << '\n';
						}
						CHECK(same);
						rows++;
					}
				}
			}
		}
	}
	CHECK(rows > 10000);
}

// Cloud cover: random clouds (some across the world's seam) and pixels, cells against the plain loop.
static void Test_cloud_cells() {
	std::mt19937                          rng(11);
	std::uniform_real_distribution<float> unit(0.0f, 1.0f);
	for (int round = 0; round < 40; round++) {
		Shaded_weather_set set;
		const int          count = 1 + static_cast<int>(rng() % 12);
		for (int m = 0; m < 3; m++) {
			Shaded_cloud_mask mask;
			mask.x0     = static_cast<int>(rng() % 200) - 150;
			mask.y0     = static_cast<int>(rng() % 200) - 150;
			mask.w      = 20 + static_cast<int>(rng() % 200);
			mask.h      = 20 + static_cast<int>(rng() % 200);
			mask.offset = static_cast<uint32_t>(set.mask_data.size());
			for (int i = 0; i < mask.w * mask.h; i++) {
				set.mask_data.push_back(static_cast<uint8_t>(rng() % 256));
			}
			set.masks.push_back(mask);
		}
		for (int c = 0; c < count; c++) {
			// Some near the edges of the world, so the masks wrap round it.
			const float wx = round % 2 ? unit(rng) * 24576.0f : (c % 2 ? 24576.0f - 40.0f * unit(rng) : 40.0f * unit(rng));
			const float wy = round % 3 ? unit(rng) * 24576.0f : (c % 2 ? 24576.0f - 40.0f * unit(rng) : 40.0f * unit(rng));
			set.clouds.push_back(Shaded_cloud{wx, wy, static_cast<int32_t>(rng() % 3), 0});
		}
		Shaded_build_cloud_cells(set);
		CHECK(set.cloud_cells.valid);
		Shaded_weather_set plain;
		plain.clouds    = set.clouds;
		plain.masks     = set.masks;
		plain.mask_data = set.mask_data;
		long covered    = 0;
		for (int i = 0; i < 40000; i++) {
			// Points over the whole range the light pass uses: a little outside the world too.
			const float x = (unit(rng) * 3074.0f - 1.0f);
			const float y = (unit(rng) * 3074.0f - 1.0f);
			// Bias half of them to the clouds.
			const Shaded_cloud& c  = set.clouds[rng() % set.clouds.size()];
			const float         qx = i % 2 ? x : (c.wx + unit(rng) * 200.0f - 100.0f) / 8.0f;
			const float         qy = i % 2 ? y : (c.wy + unit(rng) * 200.0f - 100.0f) / 8.0f;
			const float         a  = Shaded_cloud_cover_pixels(set, Shaded_point{qx, qy, 0.0f});
			const float         b  = Shaded_cloud_cover_pixels(plain, Shaded_point{qx, qy, 0.0f});
			CHECK(a == b);
			covered += b > 0.0f ? 1 : 0;
		}
		CHECK(covered > 0);
	}
	// More than 64 clouds: not valid, and the plain loop is used.
	Shaded_weather_set many;
	many.masks.push_back(Shaded_cloud_mask{
			0, 0, 4, 4, 0, {0, 0, 0}
    });
	many.mask_data.assign(16, 255);
	for (int i = 0; i < 65; i++) {
		many.clouds.push_back(Shaded_cloud{static_cast<float>(i), 0.0f, 0, 0});
	}
	Shaded_build_cloud_cells(many);
	CHECK(!many.cloud_cells.valid);
}

int main() {
	Test_box_row();
	Test_cloud_cells();
	if (failures) {
		std::cerr << failures << " checks failed\n";
		return 1;
	}
	std::cout << "shaded_speed_test: all passed\n";
	return 0;
}
