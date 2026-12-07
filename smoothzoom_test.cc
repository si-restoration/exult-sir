/*
 *  smoothzoom_test.cc - Unit tests for the smooth zoom core (data file, levels, easing, areas).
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

#include "smoothzoom_core.h"

#include <cstdlib>
#include <iostream>

using namespace Smooth_zoom_core;

static int failures = 0;

#define CHECK(cond)                                                                       \
	do {                                                                                  \
		if (!(cond)) {                                                                    \
			std::cerr << __FILE__ << ':' << __LINE__ << ": CHECK failed: " #cond << '\n'; \
			++failures;                                                                   \
		}                                                                                 \
	} while (0)

static void Test_parse() {
	Data        d;
	std::string err;
	CHECK(Parse("# comment\n\nease_ms 250\nregion 0 10 20 30 40 in   # a town\nregion 1 0 0 5 5 out\n", d, &err));
	CHECK(d.ease_ms == 250);
	CHECK(d.regions.size() == 2);
	CHECK(d.regions[0].level == level_in && d.regions[1].level == level_out);
	// An empty file is valid and empty: the feature has nothing to do.
	CHECK(Parse("", d, &err) && d.empty() && d.ease_ms == default_ease_ms);
	// Bad lines are refused whole, with the line number.
	CHECK(!Parse("region 0 10 20 30 40 sideways\n", d, &err) && d.empty() && err.find("line 1") == 0);
	CHECK(!Parse("ease_ms 400\nregion 0 30 20 10 40 in\n", d, &err) && err.find("line 2") == 0);
	CHECK(!Parse("region 0 1 2\n", d, &err));
	CHECK(!Parse("ease_ms -4\n", d, &err));
	CHECK(!Parse("zoom 3\n", d, &err));
}

static void Test_level_at() {
	Data d;
	CHECK(Parse("region 0 10 10 20 20 in\nregion 0 0 0 100 100 out\nregion 1 0 0 9 9 in\n", d));
	CHECK(Level_at(d, 0, 15, 15) == level_in);    // first match wins
	CHECK(Level_at(d, 0, 10, 20) == level_in);    // both ends included
	CHECK(Level_at(d, 0, 21, 15) == level_out);
	CHECK(Level_at(d, 0, 101, 15) == level_normal);    // no region
	CHECK(Level_at(d, 2, 5, 5) == level_normal);       // another map
	CHECK(Level_at(d, 1, 5, 5) == level_in);
	CHECK(Level_at(Data(), 0, 1, 1) == level_normal);
}

static void Test_factor_and_ease() {
	Data d;
	CHECK(Level_factor(d, level_in) == default_in);
	CHECK(Level_factor(d, level_out) == default_out);
	CHECK(Level_factor(d, level_normal) == 1.0f);
	CHECK(Parse("zoom_in 2\nzoom_out 0.5\nregion 0 0 0 1 1 in\n", d));
	CHECK(Level_factor(d, level_in) == 2.0f && Level_factor(d, level_out) == 0.5f);
	CHECK(!Parse("zoom_in 0.9\n", d));     // in must not shrink the view
	CHECK(!Parse("zoom_out 1.2\n", d));    // out must not enlarge it
	CHECK(!Parse("zoom_in 4\n", d));
	CHECK(Ease(0.0f) == 0.0f && Ease(1.0f) == 1.0f);
	CHECK(Ease(-1.0f) == 0.0f && Ease(2.0f) == 1.0f);
	float last = 0.0f;
	for (int i = 1; i <= 100; i++) {
		const float e = Ease(static_cast<float>(i) / 100.0f);
		CHECK(e >= last);
		last = e;
	}
	CHECK(Ease(0.5f) > 0.49f && Ease(0.5f) < 0.51f);
	CHECK(Ease(0.1f) < 0.1f);    // slow at the start
	CHECK(Factor_at(1.0f, 2.0f, 0.0f) == 1.0f);
	CHECK(Factor_at(1.0f, 2.0f, 1.0f) > 1.99f && Factor_at(1.0f, 2.0f, 1.0f) < 2.01f);
	CHECK(Factor_at(1.5f, 1.5f, 0.4f) == 1.5f);
	// In and out are mirror images by ratio: halfway between 1 and 2 is sqrt(2) both ways.
	CHECK(Factor_at(1.0f, 2.0f, 0.5f) > 1.414f && Factor_at(1.0f, 2.0f, 0.5f) < 1.415f);
	CHECK(Factor_at(2.0f, 1.0f, 0.5f) > 1.414f && Factor_at(2.0f, 1.0f, 0.5f) < 1.415f);
}

static void Test_area() {
	int w = 0;
	int h = 0;
	Area_at(480, 300, 1.0f, w, h);
	CHECK(w == 480 && h == 300);
	Area_at(480, 300, 1.5f, w, h);
	CHECK(w == 320 && h == 200);
	Area_at(480, 300, 0.75f, w, h);
	CHECK(w == 640 && h == 400);
	// The area shrinks as the factor grows, and stays even.
	int lw = 100000;
	for (int i = 0; i <= 20; i++) {
		Area_at(573, 241, Factor_at(0.75f, 1.5f, static_cast<float>(i) / 20.0f), w, h);
		CHECK(w <= lw && (w % 2) == 0 && (h % 2) == 0);
		lw = w;
	}
	// Never below min_area.
	Area_at(80, 80, 3.0f, w, h);
	CHECK(w == min_area && h == min_area);
}

int main() {
	Test_parse();
	Test_level_at();
	Test_factor_and_ease();
	Test_area();
	if (failures) {
		std::cerr << failures << " check(s) failed\n";
		return EXIT_FAILURE;
	}
	std::cout << "smoothzoom_test: all passed\n";
	return EXIT_SUCCESS;
}
