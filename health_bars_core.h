/**
 ** Health_bars_core.h - Enemy health bars: the bar's geometry only.
 **
 ** Portions adapted from XCAST3D (Quest of the Companions), GPL-2.0 or later,
 ** github.com/xcast3d/exult-co-op-mode (standalone/health-bars, a778ecc7f).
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
#ifndef INCL_HEALTH_BARS_CORE_H
#	define INCL_HEALTH_BARS_CORE_H 1

// Pure geometry: no game state, no SDL.  Every input and output is explicit,
// so it can be tested alone and run on any thread.

// Width of the bar's coloured part, in pixels.
constexpr int health_bar_width = 16;

struct Health_bar_rect {
	int x;
	int y;
	int w;
	int h;
};

struct Health_bar_layout {
	Health_bar_rect edge;    // Black edge behind the bar.
	Health_bar_rect lost;    // Red: health lost.
	Health_bar_rect left;    // Green: health left (w is 0 when none).
};

// True when a bar is shown: the actor has a maximum and is below it.
bool Health_bar_wanted(int health, int max_health);

// The bar's rectangles over a sprite whose screen rectangle starts at
// (shape_x, shape_y) and is shape_w wide.  The bar sits 4 pixels above the
// sprite, inside the 5 pixels Game_window::add_dirty repaints around it.
Health_bar_layout Health_bar_place(int health, int max_health, int shape_x, int shape_y, int shape_w);

#endif
