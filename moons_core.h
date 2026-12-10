/*
 *  moons_core.h - Moon phases and positions from the game clock (pure functions).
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
#ifndef MOONS_CORE_H
#define MOONS_CORE_H
#include <cstdint>
#include <string>
#include <vector>

/*
 *  The moons are data (moons.txt, bundled for Black Gate or in <PATCH>): a
 *  cycle in days, an offset, a number of phases, a strength, a colour and the
 *  tilt of the arc.  Phase and position are worked out from the game's day,
 *  hour and minute, so nothing is saved.  No SDL and no game state.  See
 *  docs/moons.md.
 */
namespace Moons {
	struct Moon_def {
		std::string name;
		float       cycle_days  = 1.0f;      // Days from one new moon to the next.
		float       offset_days = 0.0f;      // Days added to the game's day before the cycle is taken.
		int         phases      = 8;         // Phases in a cycle (changed at midnight).
		float       strength    = 100.0f;    // Light of a full moon high up, per cent.
		uint8_t     r = 255, g = 255, b = 255;
		float       tilt_deg = 0.0f;    // Turns the arc away from the sun's, degrees.
	};

	struct Data {
		std::vector<Moon_def> moons;
		float                 full_transit_hour = 1.0f;     // The full moon is highest at this hour.
		float                 arc_hours         = 12.0f;    // Hours a moon is up.

		bool empty() const {
			return moons.empty();
		}
	};

	// One moon at a time of day.
	struct Moon_state {
		int   phase        = 0;       // 0 = new, phases / 2 = full.
		float illum        = 0.0f;    // 0 (new) to 1 (full).
		float transit_hour = 0.0f;    // Hour it is highest, 0 to 24.
		float up           = 0.0f;    // Sine of its hour angle: 0 when set, 1 at its highest.
		float dir_x        = 0.0f;    // Unit direction towards it in the ground plane (x east, y south), 0,0 when down.
		float dir_y        = 0.0f;
		float elevation    = 0.0f;    // Radians above the horizon (0.17 + 0.71 * up as the sun's), 0 when down.
	};

	// Reads moons.txt: '#' comments; "moon NAME CYCLE_DAYS OFFSET_DAYS PHASES STRENGTH R G B TILT", "full_transit HOUR",
	// "arc HOURS".  A bad line ignores the whole file: false, data empty, and "MOONS: ... ignored, line N: why" in *error
	// (may be null).
	bool Parse(const std::string& text, Data& out, std::string* error);
	// The phase index of a moon on a game day (changes at midnight).
	int Phase(const Moon_def& moon, int day);
	// One moon's state at day, hour, minute.
	Moon_state State(const Data& data, const Moon_def& moon, int day, int hour, int minute);
	// All the moons' states, in data order (empty with empty data).
	std::vector<Moon_state> States(const Data& data, int day, int hour, int minute);
}    // namespace Moons
#endif
