/**
 ** Party_formation_core.cc - The party's formations: spots and offsets only.
 **
 ** Portions adapted from XCAST3D (Quest of the Companions), GPL-2.0 or later,
 ** github.com/xcast3d/exult-co-op-mode (standalone/formation, 552e30f98).
 **/
/*  Copyright (C) 2026  The Exult Team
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

#include "party_formation_core.h"

/*
 *  The formation as the original game has it (checked in DOSBox), one shape
 *  for each number of followers, rather than Exult's tree (each member two
 *  tiles behind and to one side of another, so a big party fanned out into a
 *  wide triangle).  The first followers are nearest the leader; the order is
 *  the party's (Shift+O).  The original had seven followers; the eighth row
 *  is the Edition's (the party cap is eight).
 */
namespace {
	constexpr Formation_xy formation_spots[formation_max][formation_max] = {
			{{2, 2}},
			{{-2, 2}, {2, 2}},
			{{-2, 2}, {2, 2}, {0, 4}},
			{{-2, 2}, {2, 2}, {-1, 4}, {1, 4}},
			{{-2, 2}, {2, 2}, {-2, 4}, {2, 4}, {0, 6}},
			{{-2, 2}, {2, 2}, {-1, 4}, {1, 4}, {-2, 6}, {2, 6}},
			{{-2, 2}, {2, 2}, {-3, 4}, {0, 4}, {3, 4}, {-2, 6}, {2, 6}},
			{{-2, 2}, {2, 2}, {-3, 4}, {0, 4}, {3, 4}, {-3, 6}, {0, 6}, {3, 6}},
	};
}    // namespace

Formation_xy Formation_spot_at(int count, int k) {
	return formation_spots[count - 1][k];
}

Formation_xy Formation_offset(Formation_xy spot, int face, bool mirror) {
	const int x = mirror ? -spot.x : spot.x;
	const int y = spot.y;
	switch (face) {
	case 1:    // East: its right is south, behind it west.
		return {-y, x};
	case 2:    // South.
		return {-x, -y};
	case 3:    // West: its right is north, behind it east.
		return {y, -x};
	default:    // North.
		return {x, y};
	}
}

int Formation_guide(int count, int k) {
	const Formation_xy me   = formation_spots[count - 1][k];
	int                best = -1;
	int                dist = me.x * me.x + me.y * me.y;
	for (int i = 0; i < count; ++i) {
		const Formation_xy o = formation_spots[count - 1][i];
		if (o.y >= me.y) {
			continue;
		}
		const int d = (o.x - me.x) * (o.x - me.x) + (o.y - me.y) * (o.y - me.y);
		if (d < dist) {
			dist = d;
			best = i;
		}
	}
	return best;
}

int Formation_mirror_cost(int count, int face, bool mirror, const Formation_xy* at) {
	int total = 0;
	for (int k = 0; k < count; ++k) {
		const Formation_xy want = Formation_offset(formation_spots[count - 1][k], face, mirror);
		const int          dx   = at[k].x - want.x;
		const int          dy   = at[k].y - want.y;
		total += dx * dx + dy * dy;
	}
	return total;
}
