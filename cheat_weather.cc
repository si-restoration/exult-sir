/*
 *  cheat_weather.cc - Set the weather and the time of day (cheat window).
 *
 *  Copyright (C) 2026  The Exult Team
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
#include "cheat_weather.h"

#include "cheat.h"
#include "effects.h"
#include "egg.h"
#include "gameclk.h"
#include "gamewin.h"

#include <algorithm>

namespace Cheat_weather {
	namespace {
		constexpr const char* kind_keys[kind_count]        = {"clear", "cloudy", "overcast", "fog", "rain", "storm", "snow"};
		constexpr const char* tod_keys[time_of_day_count]  = {"dawn", "noon", "dusk", "night"};
		constexpr int         tod_hours[time_of_day_count] = {5, 12, 20, 23};
	}    // namespace

	const char* key(Kind kind) {
		return kind_keys[int(kind)];
	}

	bool from_key(const std::string& name, Kind& kind) {
		for (int i = 0; i < kind_count; i++) {
			if (name == kind_keys[i]) {
				kind = Kind(i);
				return true;
			}
		}
		return false;
	}

	int game_minutes(int real_minutes) {
		if (real_minutes <= 0) {
			return 0;
		}
		// One game minute is ticks_per_minute frames of std_delay ms.
		const int minute_ms = std::max(Game_window::get_instance()->get_std_delay(), 1) * ticks_per_minute;
		return std::max(1, real_minutes * 60000 / minute_ms);
	}

	bool stop() {
		if (!cheat()) {
			return false;
		}
		Game_window::get_instance()->get_effects()->remove_weather_effects();
		return true;
	}

	bool start(Kind kind, int real_minutes) {
		if (!cheat()) {
			return false;
		}
		// One kind at a time; this also clears what an egg started.
		Effects_manager* eman = Game_window::get_instance()->get_effects();
		eman->remove_weather_effects();
		const int len = game_minutes(real_minutes);
		switch (kind) {
		case Kind::clear:
			break;
		case Kind::cloudy:
			Egg_object::set_weather(6, len);
			break;
		case Kind::overcast:
			Egg_object::set_weather(5, len);
			break;
		case Kind::fog:
			Egg_object::set_weather(4, len);
			break;
		case Kind::rain:
			eman->start_rain(len ? len : 6000);
			break;
		case Kind::storm:
			Egg_object::set_weather(2, len);
			break;
		case Kind::snow:
			Egg_object::set_weather(1, len);
			break;
		}
		return true;
	}

	const char* key(Time_of_day tod) {
		return tod_keys[int(tod)];
	}

	bool from_key(const std::string& name, Time_of_day& tod) {
		for (int i = 0; i < time_of_day_count; i++) {
			if (name == tod_keys[i]) {
				tod = Time_of_day(i);
				return true;
			}
		}
		return false;
	}

	int hour_of(Time_of_day tod) {
		return tod_hours[int(tod)];
	}

	bool set_time(int hour, int minute) {
		if (!cheat() || hour < 0 || hour > 23 || minute < 0 || minute > 59) {
			return false;
		}
		Game_window* gwin = Game_window::get_instance();
		Game_clock*  clk  = gwin->get_clock();
		clk->set_ticks(0);
		clk->set_minute(minute);
		clk->set_hour(hour);
		clk->reset_palette();
		gwin->schedule_npcs(hour);
		return true;
	}
}    // namespace Cheat_weather
