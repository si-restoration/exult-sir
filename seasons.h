/*
 *  seasons.h - Seasons, the game side.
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
#ifndef SEASONS_H
#define SEASONS_H
#include "environment_core.h"
#include "seasons_core.h"

#include <string>

/*
 *  The game side of the seasons (docs/seasons.md). Off unless config/video/seasons/enabled is yes (or EXULT_SEASONS=1):
 *  then nothing is read, allocated or computed, no hook does more than test one flag, and the game is stock. On and
 *  with data (<PATCH>/seasons.txt, else the one bundled with the game), the state is worked out once per game minute
 *  from the clock and the Avatar's tile, the season's colour look is handed to Lut_look (a look the player chose
 *  wins), and the state is added to the weather state (Environment::weather) for later weather marks and particles.
 *  It never touches the weather eggs.
 */
class Season_system {
public:
	static Season_system& get();
	// config/video/seasons/enabled (read once; refresh_config reads it again).
	static bool wanted();
	// Reads the options again and loads or drops the data; the Options apply path calls this.
	static void refresh_config();

	// On, with data.
	bool active() const {
		return on && !data.empty();
	}

	// Work the state out now (the clock calls this once per game minute, the tests when they change the clock).
	void update();

	// The state at the last update (the stock state while not active).
	const Seasons::State& state() const {
		return current;
	}

	// Add the season, the day of the year and the temperature to a weather state (left alone while not active).
	void fill(Environment_core::Weather_state& ws) const;

	const Seasons::Data& get_data() const {
		return data;
	}

	// The look handed to Lut_look at the last update (name empty: none).
	const Seasons::Look& look() const {
		return pushed;
	}

	// Updates since the game started: 0 while off (the proof that nothing is computed).
	long updates() const {
		return update_count;
	}

	// Strength of the season looks, per cent of the data's (config/video/seasons/strength).
	int strength() const {
		return strength_pct;
	}

private:
	Season_system() = default;
	void           load();
	bool           loaded = false;
	bool           on     = false;
	Seasons::Data  data;
	Seasons::State current;
	Seasons::Look  pushed;
	int            strength_pct = 100;
	long           update_count = 0;
};
#endif
