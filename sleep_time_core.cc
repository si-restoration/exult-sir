/**
 ** sleep_time_core.cc - Sleep with time passing: the maths only.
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

#include "sleep_time_core.h"

#include <algorithm>
#include <cmath>

namespace Sleep_time_core {

	int Round_minutes(int minutes) {
		minutes += 7;    // Round to nearest 15 minutes, as Game_clock::increment does.
		return minutes - minutes % 15;
	}

	int Clamp_seconds(int seconds) {
		return std::clamp(seconds, 3, 60);
	}

	long Lapse_ms(int minutes, int seconds_per_night) {
		const long ms = static_cast<long>(Clamp_seconds(seconds_per_night)) * 1000 * minutes / 480;
		return std::max(3000L, ms);
	}

	double Ease(double t) {
		t = std::clamp(t, 0.0, 1.0);
		return t * t * (3.0 - 2.0 * t);
	}

	double Hurry_ease(double from, long since_hurry_ms, long hurry_ms) {
		from = std::clamp(from, 0.0, 1.0);
		if (hurry_ms <= 0) {
			return 1.0;
		}
		return from + (1.0 - from) * Ease(static_cast<double>(since_hurry_ms) / static_cast<double>(hurry_ms));
	}

	long Ticks_at(double ease, long total_ticks) {
		return std::lround(std::clamp(ease, 0.0, 1.0) * static_cast<double>(total_ticks));
	}

	void View_time(long start_total_minutes, long minutes, double ease, int& hour, int& minute, int& ticks) {
		const long total_ticks = minutes * ticks_per_minute;
		const long at          = Ticks_at(ease, total_ticks);
		const long abs_minutes = start_total_minutes + at / ticks_per_minute;
		ticks                  = static_cast<int>(at % ticks_per_minute);
		minute                 = static_cast<int>(abs_minutes % 60);
		hour                   = static_cast<int>((abs_minutes / 60) % 24);
	}

}    // namespace Sleep_time_core
