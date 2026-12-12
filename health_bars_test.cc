/*
 *  Health_bars_test.cc - Unit test for the enemy health bar geometry
 *  (health_bars_core).
 *
 *  Portions adapted from XCAST3D (Quest of the Companions), GPL-2.0 or later.
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation; either version 2 of the License, or
 *  (at your option) any later version.
 */
#ifdef HAVE_CONFIG_H
#	include <config.h>
#endif

#include "health_bars_core.h"

#include <cstdio>

static int failures = 0;

#define CHECK(cond)                                                     \
	do {                                                                \
		if (!(cond)) {                                                  \
			std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
			++failures;                                                 \
		}                                                               \
	} while (0)

int main() {
	// Who gets a bar: below full health with a maximum.
	CHECK(!Health_bar_wanted(10, 10));
	CHECK(!Health_bar_wanted(12, 10));
	CHECK(!Health_bar_wanted(5, 0));
	CHECK(!Health_bar_wanted(0, -3));
	CHECK(Health_bar_wanted(9, 10));
	CHECK(Health_bar_wanted(0, 10));
	CHECK(Health_bar_wanted(-4, 10));

	// Layout over a sprite at (100, 50), 20 wide.
	Health_bar_layout half = Health_bar_place(5, 10, 100, 50, 20);
	CHECK(half.lost.x == 102 && half.lost.y == 46 && half.lost.w == 16 && half.lost.h == 2);
	CHECK(half.left.x == 102 && half.left.y == 46 && half.left.w == 8 && half.left.h == 2);
	CHECK(half.edge.x == 101 && half.edge.y == 45 && half.edge.w == 18 && half.edge.h == 4);
	// The whole bar stays within the 5 pixels above the sprite.
	CHECK(half.edge.y >= 50 - 5);

	// Fill is clamped: none when dead or negative, full at the maximum.
	CHECK(Health_bar_place(0, 10, 0, 0, 16).left.w == 0);
	CHECK(Health_bar_place(-7, 10, 0, 0, 16).left.w == 0);
	CHECK(Health_bar_place(10, 10, 0, 0, 16).left.w == health_bar_width);
	CHECK(Health_bar_place(99, 10, 0, 0, 16).left.w == health_bar_width);
	CHECK(Health_bar_place(1, 10, 0, 0, 16).left.w == 1);
	// A narrow sprite centres the bar over it, even left of its edge.
	CHECK(Health_bar_place(5, 10, 100, 50, 8).lost.x == 96);
	// No maximum: no fill, no crash.
	CHECK(Health_bar_place(5, 0, 0, 0, 16).left.w == 0);

	if (failures == 0) {
		std::printf("health_bars_test: all passed\n");
	}
	return failures == 0 ? 0 : 1;
}
