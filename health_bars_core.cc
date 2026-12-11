/**
 ** Health_bars_core.cc - Enemy health bars: the bar's geometry only.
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
#ifdef HAVE_CONFIG_H
#	include <config.h>
#endif

#include "health_bars_core.h"

#include <algorithm>

bool Health_bar_wanted(int health, int max_health) {
	return max_health > 0 && health < max_health;
}

Health_bar_layout Health_bar_place(int health, int max_health, int shape_x, int shape_y, int shape_w) {
	const int         bx   = shape_x + (shape_w - health_bar_width) / 2;
	const int         by   = shape_y - 4;
	const int         fill = max_health > 0 ? std::clamp(health * health_bar_width / max_health, 0, health_bar_width) : 0;
	Health_bar_layout out;
	out.edge = {bx - 1, by - 1, health_bar_width + 2, 4};
	out.lost = {bx, by, health_bar_width, 2};
	out.left = {bx, by, fill, 2};
	return out;
}
