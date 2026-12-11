/*
 *  seasons_core.h - Seasons and climate from the game clock (pure functions).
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
#ifndef SEASONS_CORE_H
#define SEASONS_CORE_H
#include <string>
#include <vector>

/*
 *  Seasons are data (seasons.txt, bundled for Serpent Isle or in <PATCH>): the length of a season, a temperature per
 *  season for the south and for the frozen north, a colour look per season, and the climate line that divides the two
 *  (tiles on or above it, y smaller, are the north). The season, the day of the year and the temperature are worked
 *  out from the game's day, hour and minute and the place, so nothing is saved. No SDL and no game state. See
 *  docs/seasons.md.
 *
 *  seasons.txt, one row per line, '#' starts a comment:
 *    season_days N                 game days in a season, 1 to 365 (default 30; a year is four seasons)
 *    start_day N                   day of the year of game day 0, from 0 (the first day of spring); default 0
 *    swing DEGREES                 warmest hour minus coldest hour, 0 to 40 (default 8); coldest at 04:00
 *    temp south|north A B C D      mean temperature (Celsius) in the middle of spring, summer, autumn and winter
 *    north_strength A B C D        per cent (0 to 100) of the winter look the north keeps in spring, summer, autumn and
 *                                  winter (default 100 in each): the north is only less harsh in summer
 *    grade SEASON LOOK [PERCENT]   the colour look (a .cube name, see docs/lut_looks.md) for SEASON; PERCENT default 100
 *    line X Y                      a point of the climate line on map 0, X rising from row to row; the line is straight
 *                                  between points and flat beyond the first and last
 */
namespace Seasons {
	enum class Season : int {
		spring = 0,
		summer,
		autumn,
		winter
	};
	constexpr int season_count = 4;
	const char*   Season_name(Season s);
	bool          Season_from_name(const std::string& name, Season& out);

	struct Point {
		int x = 0, y = 0;
	};

	struct Grade_row {
		std::string look;    // Empty: no look for the season.
		int         percent = 100;
	};

	struct Data {
		int                season_days = 30;
		int                start_day   = 0;
		float              swing       = 8.0f;
		float              south[season_count]{11.0f, 21.0f, 10.0f, 1.0f};
		float              north[season_count]{-8.0f, -2.0f, -9.0f, -16.0f};
		int                north_strength[season_count]{100, 100, 100, 100};
		Grade_row          grade[season_count];
		std::vector<Point> line;
		int                rows = 0;    // Rows read; 0 means there was no data.

		bool empty() const {
			return rows == 0;
		}

		int year_days() const {
			return season_days * season_count;
		}
	};

	// What the clock and the place say. Season is the calendar's; climate_season is what the place feels: the north is
	// winter all year (north_strength says how hard).
	struct State {
		Season season         = Season::spring;
		Season climate_season = Season::spring;
		int    day_of_year    = 0;        // 0-based, 0 to year_days - 1.
		int    season_day     = 0;        // 0-based day of the season.
		int    year           = 0;        // Whole years since game day 0 (with start_day).
		float  temperature    = 0.0f;     // Celsius.
		bool   north          = false;    // Above the climate line.
		bool   world          = true;     // Map 0, the outdoor world; elsewhere the season only keeps the clock's values.
	};

	struct Look {
		std::string name;    // Empty: no look.
		int         strength = 0;
	};

	// Reads seasons.txt. A bad line ignores the whole file: false, data empty, and "SEASONS: ignored, line N: why" in
	// *error (may be null).
	bool Parse(const std::string& text, Data& out, std::string* error);
	// The climate line's y at x (the line is empty: -1).
	float Line_y(const Data& data, int x);
	// A tile of a map is in the frozen north: map 0, with a line, y on or above it.
	bool Is_north(const Data& data, int map, int tx, int ty);
	// The day of the year (0-based) of a game day.
	int    Day_of_year(const Data& data, int day);
	Season Season_of(const Data& data, int day_of_year);
	// The state at a game day, hour and minute for a tile of a map.
	State At(const Data& data, int day, int hour, int minute, int map, int tx, int ty);
	// The colour look for a state (name empty when the data has none for it, or off the world map).
	Look Look_for(const Data& data, const State& state);
}    // namespace Seasons
#endif
