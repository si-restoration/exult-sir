/*
 *  Party_formation_test.cc - Unit test for the party's formation geometry
 *  (party_formation_core) and the sideways turn (dir.cc).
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

#include "dir.h"
#include "party_formation_core.h"

#include <cstdio>
#include <cstdlib>

static int failures = 0;

#define CHECK(cond)                                                            \
	do {                                                                       \
		if (!(cond)) {                                                         \
			std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);        \
			++failures;                                                        \
		}                                                                      \
	} while (0)

static bool Same(Formation_xy a, Formation_xy b) {
	return a.x == b.x && a.y == b.y;
}

int main() {
	for (int count = 1; count <= formation_max; ++count) {
		for (int face = 0; face < 4; ++face) {
			for (int mirror = 0; mirror < 2; ++mirror) {
				Formation_xy offs[formation_max];
				for (int k = 0; k < count; ++k) {
					offs[k] = Formation_offset(Formation_spot_at(count, k), face, mirror != 0);
					CHECK(offs[k].x != 0 || offs[k].y != 0);    // Never on the leader.
					CHECK(std::abs(offs[k].x) <= 7 && std::abs(offs[k].y) <= 7);
					for (int j = 0; j < k; ++j) {
						CHECK(!Same(offs[j], offs[k]));    // All distinct.
					}
				}
			}
		}
		// Front rows first: row k is never behind row k + 1 (facing north,
		// behind is larger y).
		for (int k = 0; k + 1 < count; ++k) {
			CHECK(Formation_spot_at(count, k).y <= Formation_spot_at(count, k + 1).y);
		}
		// Mirroring twice gives the original; a mirrored spot is the spot
		// with x negated.
		for (int k = 0; k < count; ++k) {
			const Formation_xy s = Formation_spot_at(count, k);
			for (int face = 0; face < 4; ++face) {
				CHECK(Same(Formation_offset({-s.x, s.y}, face, true), Formation_offset(s, face, false)));
				CHECK(Same(Formation_offset({-s.x, s.y}, face, false), Formation_offset(s, face, true)));
			}
			// Facing south is facing north turned about.
			const Formation_xy n = Formation_offset(s, 0, false);
			const Formation_xy o = Formation_offset(s, 2, false);
			CHECK(o.x == -n.x && o.y == -n.y);
			// East is north turned a quarter: (x, y) -> (-y, x).
			const Formation_xy e = Formation_offset(s, 1, false);
			CHECK(e.x == -n.y && e.y == n.x);
		}
		// Guides: the first row follows the leader, others one of the spots
		// ahead of them.
		for (int k = 0; k < count; ++k) {
			const int g = Formation_guide(count, k);
			CHECK(g < k);
			if (g >= 0) {
				CHECK(Formation_spot_at(count, g).y < Formation_spot_at(count, k).y);
			}
		}
		// A party standing in the formation costs nothing; its mirror image
		// costs the same only if the formation is symmetric.
		for (int face = 0; face < 4; ++face) {
			Formation_xy at[formation_max];
			for (int k = 0; k < count; ++k) {
				at[k] = Formation_offset(Formation_spot_at(count, k), face, true);
			}
			CHECK(Formation_mirror_cost(count, face, true, at) == 0);
			CHECK(Formation_mirror_cost(count, face, false, at) >= 0);
		}
	}
	// Eight followers have their own row of eight tiles.
	CHECK(formation_max == 8);
	// Turning right around goes through a sideways step; other turns don't.
	CHECK(Turning_facing(north, south) == east);
	CHECK(Turning_facing(south, north) == east);
	CHECK(Turning_facing(east, west) == south);
	CHECK(Turning_facing(west, east) == south);
	CHECK(Turning_facing(north, north) == north);
	CHECK(Turning_facing(north, east) == east);
	CHECK(Turning_facing(east, south) == south);
	CHECK(Turning_facing(south, west) == west);
	std::printf("party_formation_test: %s (%d failures)\n", failures ? "FAIL" : "PASS", failures);
	return failures ? 1 : 0;
}
