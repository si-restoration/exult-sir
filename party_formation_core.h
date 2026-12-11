/**
 ** Party_formation_core.h - The party's formations: spots and offsets only.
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

#ifndef INCL_PARTY_FORMATION_CORE_H
#define INCL_PARTY_FORMATION_CORE_H 1

// Pure geometry: no game state, no SDL.  Every input and output is explicit,
// so it can be tested alone and run on any thread.

// Followers a formation holds (the party's size without the Avatar).
constexpr int formation_max = 8;

// Tiles from the leader: x to its right, y behind it, with it facing north.
struct Formation_xy {
	int x;
	int y;
};

// The spot of follower 'k' (0 is nearest the leader) in a formation of
// 'count' followers (1 to formation_max), facing north.
Formation_xy Formation_spot_at(int count, int k);

// A spot as tiles from the leader, for the way the formation faces (0-3:
// north, east, south, west), mirrored (left and right exchanged) or not.
Formation_xy Formation_offset(Formation_xy spot, int face, bool mirror);

// Who follower 'k' keeps near while stepping: the nearest spot in a row
// ahead of it, or the leader (-1).
int Formation_guide(int count, int k);

// How far a party is from a formation: the sum of squared distances between
// each follower and its spot.  'at' holds each follower's tiles from the
// leader, in formation order ('count' of them).
int Formation_mirror_cost(int count, int face, bool mirror, const Formation_xy* at);

#endif
