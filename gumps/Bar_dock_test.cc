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
/*
 *  Unit test for Bar_dock (run by make check): edge names, snapping, docking and nudging. No game is needed.
 */
#ifdef HAVE_CONFIG_H
#	include <config.h>
#endif
#include "Bar_dock.h"

#include <cstdio>
using namespace Bar_dock;
using Bar_layout::Area;
using Bar_layout::Point;
static int failures = 0;
#define CHECK(cond)                                                    \
	do {                                                               \
		if (!(cond)) {                                                 \
			std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #cond); \
			++failures;                                                \
		}                                                              \
	} while (0)

int main() {
	const Area a{0, 0, 320, 200};
	// Names round-trip; anything unknown is the top edge.
	for (Edge e : {Edge::top, Edge::bottom, Edge::left, Edge::right}) {
		CHECK(edge_from(edge_name(e)) == e);
	}
	CHECK(edge_from("") == Edge::top && edge_from("middle") == Edge::top);
	CHECK(!is_vertical(Edge::top) && !is_vertical(Edge::bottom) && is_vertical(Edge::left) && is_vertical(Edge::right));
	// Docking: centred along the edge, flush against it.
	CHECK(dock_at(Edge::top, 100, 28, a) == Point({110, 0}));
	CHECK(dock_at(Edge::bottom, 100, 28, a) == Point({110, 172}));
	CHECK(dock_at(Edge::left, 28, 100, a) == Point({0, 50}));
	CHECK(dock_at(Edge::right, 28, 100, a) == Point({292, 50}));
	// A bar larger than the area sits at 0.
	CHECK(dock_at(Edge::top, 400, 28, a) == Point({0, 0}));
	CHECK(dock_at(Edge::left, 28, 300, a) == Point({0, 0}));
	// Snapping: within the threshold of an edge, flush against it, the other coordinate unchanged.
	{
		const Snap top = snap({100, 6}, 100, 28, a, 8);
		CHECK(top.edge && *top.edge == Edge::top && top.pos == Point({100, 0}));
		const Snap bottom = snap({100, 165}, 100, 28, a, 8);
		CHECK(bottom.edge && *bottom.edge == Edge::bottom && bottom.pos == Point({100, 172}));
		const Snap left = snap({7, 80}, 28, 100, a, 8);
		CHECK(left.edge && *left.edge == Edge::left && left.pos == Point({0, 80}));
		const Snap right = snap({285, 80}, 28, 100, a, 8);
		CHECK(right.edge && *right.edge == Edge::right && right.pos == Point({292, 80}));
		// Exactly at the threshold snaps, one past it does not.
		CHECK(snap({100, 8}, 100, 28, a, 8).edge);
		const Snap far_side = snap({100, 9}, 100, 28, a, 8);
		CHECK(!far_side.edge && far_side.pos == Point({100, 9}));
		// Mid area: nothing. A threshold of 0 snaps only a bar already flush.
		CHECK(!snap({100, 80}, 100, 28, a, 8).edge);
		CHECK(!snap({100, 1}, 100, 28, a, 0).edge && snap({100, 0}, 100, 28, a, 0).edge);
		// The nearest edge wins; a tie goes top, bottom, left, right.
		const Snap corner = snap({2, 5}, 100, 28, a, 8);
		CHECK(corner.edge && *corner.edge == Edge::left);
		CHECK(*snap({4, 4}, 100, 28, a, 8).edge == Edge::top);
	}
	// Nudging moves by the step and stops at the area.
	{
		CHECK(nudge({100, 50}, 21, 0, 100, 28, a) == Point({121, 50}));
		CHECK(nudge({100, 50}, 0, -21, 100, 28, a) == Point({100, 29}));
		CHECK(nudge({5, 5}, -21, -21, 100, 28, a) == Point({0, 0}));
		CHECK(nudge({215, 170}, 21, 21, 100, 28, a) == Point({220, 172}));
	}
	if (failures == 0) {
		std::printf("bar_dock_test: PASS\n");
	}
	return failures == 0 ? 0 : 1;
}
