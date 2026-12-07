/*
 *  smoothzoom_core.h - The pure parts of the smooth camera zoom (no SDL, no game state).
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
#ifndef SMOOTHZOOM_CORE_H
#define SMOOTHZOOM_CORE_H

#include <string>
#include <vector>

/*
 *  Smooth camera zoom, the pure parts: the region data (zoom_regions.txt), the zoom factor of
 *  each level, the game area at a factor and the easing. The game side (smoothzoom.h) reads the
 *  data, watches where the Avatar is and sets the game area; this file is arithmetic only, so it
 *  is tested alone (smoothzoom_test.cc) and its work can move to another core or a GPU pass.
 *
 *  A level is a zoom factor over the game area of the video settings: normal is 1 (the
 *  settings' own view), in shows less of the world, bigger (factor above 1), out shows more of
 *  it, smaller (factor below 1).
 *
 *  Data file, one entry per line, '#' starts a comment:
 *    ease_ms N                       time of a change of level in ms (default 400, 0 to 5000)
 *    zoom_in F                       factor of the in level (default 1.5, 1 to 3)
 *    zoom_out F                      factor of the out level (default 0.75, 0.5 to 1)
 *    region MAP X0 Y0 X1 Y1 LEVEL    tiles X0..X1, Y0..Y1 of map MAP, both ends included;
 *                                    LEVEL is in, normal or out. The first region that holds the
 *                                    tile wins; a tile in no region is normal.
 */
namespace Smooth_zoom_core {
	constexpr int level_out    = -1;
	constexpr int level_normal = 0;
	constexpr int level_in     = 1;

	constexpr int   default_ease_ms = 400;
	constexpr float default_in      = 1.5f;
	constexpr float default_out     = 0.75f;
	constexpr int   min_area        = 64;    // game pixels, each way

	struct Region {
		int map   = 0;
		int x0    = 0;
		int y0    = 0;
		int x1    = 0;
		int y1    = 0;
		int level = level_normal;
	};

	struct Data {
		std::vector<Region> regions;
		int                 ease_ms = default_ease_ms;
		float               in      = default_in;
		float               out     = default_out;

		bool empty() const {
			return regions.empty();
		}
	};

	// Parse the file text. False (with "line N: why" in error, if given) on a bad line; out is then empty.
	bool Parse(const std::string& text, Data& out, std::string* error = nullptr);
	// The level of a tile (normal when no region holds it).
	int Level_at(const Data& data, int map, int tx, int ty);
	// The zoom factor of a level.
	float Level_factor(const Data& data, int level);
	// Easing of a change of level: 0 to 1, slow at both ends (smoothstep). Input outside 0 .. 1 is clamped.
	float Ease(float t);
	// The factor part way through a change from factor from to factor to, progress 0 .. 1 (already eased),
	// interpolated by ratio so a step in looks as fast as the same step out.
	float Factor_at(float from, float to, float progress);
	// The game area (game pixels) that shows a base_w by base_h area zoomed by factor: the base over the
	// factor, rounded to an even number, at least min_area each way.
	void Area_at(int base_w, int base_h, float factor, int& game_w, int& game_h);
}    // namespace Smooth_zoom_core

#endif
