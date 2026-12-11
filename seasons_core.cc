/*
 *  seasons_core.cc - Seasons and climate from the game clock (pure functions).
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
#ifdef HAVE_CONFIG_H
#	include <config.h>
#endif
#include "seasons_core.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <sstream>

namespace Seasons {
	constexpr double pi = 3.14159265358979323846;

	const char* Season_name(Season s) {
		static const char* const names[season_count] = {"spring", "summer", "autumn", "winter"};
		const int                i                   = static_cast<int>(s);
		return i >= 0 && i < season_count ? names[i] : "?";
	}

	bool Season_from_name(const std::string& name, Season& out) {
		for (int i = 0; i < season_count; i++) {
			if (name == Season_name(static_cast<Season>(i))) {
				out = static_cast<Season>(i);
				return true;
			}
		}
		return false;
	}

	static bool Number(std::istringstream& words, float& v) {
		std::string word;
		if (!(words >> word)) {
			return false;
		}
		char* end = nullptr;
		v         = std::strtof(word.c_str(), &end);
		return !word.empty() && *end == '\0' && std::isfinite(v);
	}

	// A look name is a plain word (it names a file in <PATCH>/luts).
	static bool Plain_name(const std::string& s) {
		return !s.empty() && s.size() <= 40 && std::all_of(s.begin(), s.end(), [](unsigned char c) {
			return std::isalnum(c) || c == '_' || c == '-';
		});
	}

	bool Parse(const std::string& text, Data& out, std::string* error) {
		Data               data;
		std::istringstream lines(text);
		std::string        line;
		int                number = 0;
		auto               fail   = [&](const std::string& why) {
            out = Data();
            if (error) {
                *error = "SEASONS: ignored, line " + std::to_string(number) + ": " + why;
            }
            return false;
		};
		while (std::getline(lines, line)) {
			number++;
			if (const auto hash = line.find('#'); hash != std::string::npos) {
				line.erase(hash);
			}
			std::istringstream words(line);
			std::string        kind;
			if (!(words >> kind)) {
				continue;
			}
			std::string extra;
			float       v[season_count];
			if (kind == "season_days" || kind == "start_day" || kind == "swing") {
				float n = 0;
				if (!Number(words, n) || (words >> extra)) {
					return fail(kind + " wants one number");
				}
				if (kind == "season_days") {
					if (n < 1.0f || n > 365.0f || n != std::floor(n)) {
						return fail("season_days must be a whole number, 1 to 365");
					}
					data.season_days = static_cast<int>(n);
				} else if (kind == "start_day") {
					if (n < 0.0f || n != std::floor(n) || n > 1460.0f) {
						return fail("start_day must be a whole number, 0 or more");
					}
					data.start_day = static_cast<int>(n);
				} else {
					if (n < 0.0f || n > 40.0f) {
						return fail("swing must be 0 to 40");
					}
					data.swing = n;
				}
			} else if (kind == "temp") {
				std::string where;
				if (!(words >> where) || (where != "south" && where != "north")) {
					return fail("temp wants south or north, then four temperatures");
				}
				for (float& f : v) {
					if (!Number(words, f) || f < -80.0f || f > 80.0f) {
						return fail("temp wants four temperatures, -80 to 80");
					}
				}
				if (words >> extra) {
					return fail("too many values on a temp row");
				}
				std::copy(v, v + season_count, where == "south" ? data.south : data.north);
			} else if (kind == "north_strength") {
				for (float& f : v) {
					if (!Number(words, f) || f < 0.0f || f > 100.0f) {
						return fail("north_strength wants four percentages, 0 to 100");
					}
				}
				if (words >> extra) {
					return fail("too many values on a north_strength row");
				}
				for (int i = 0; i < season_count; i++) {
					data.north_strength[i] = static_cast<int>(std::lround(v[i]));
				}
			} else if (kind == "grade") {
				std::string season_name, look;
				Season      season{};
				if (!(words >> season_name >> look) || !Season_from_name(season_name, season)) {
					return fail("grade wants SEASON LOOK [PERCENT]");
				}
				if (!Plain_name(look)) {
					return fail("a look name is letters, digits, _ and - only");
				}
				float percent = 100.0f;
				if (words >> extra) {
					char* end = nullptr;
					percent   = std::strtof(extra.c_str(), &end);
					if (*end != '\0' || !std::isfinite(percent) || percent < 0.0f || percent > 100.0f) {
						return fail("grade percent must be 0 to 100");
					}
					if (words >> extra) {
						return fail("too many values on a grade row");
					}
				}
				data.grade[static_cast<int>(season)] = {look, static_cast<int>(std::lround(percent))};
			} else if (kind == "line") {
				float x = 0, y = 0;
				if (!Number(words, x) || !Number(words, y) || (words >> extra)) {
					return fail("line wants X Y");
				}
				if (x < 0.0f || x > 8192.0f || y < 0.0f || y > 8192.0f || x != std::floor(x) || y != std::floor(y)) {
					return fail("line points are whole tiles, 0 to 8192");
				}
				if (!data.line.empty() && static_cast<int>(x) <= data.line.back().x) {
					return fail("line X must rise from row to row");
				}
				data.line.push_back({static_cast<int>(x), static_cast<int>(y)});
			} else {
				return fail("unknown row '" + kind + "'");
			}
			data.rows++;
		}
		out = data;
		return true;
	}

	float Line_y(const Data& data, int x) {
		const auto& l = data.line;
		if (l.empty()) {
			return -1.0f;
		}
		if (x <= l.front().x) {
			return static_cast<float>(l.front().y);
		}
		if (x >= l.back().x) {
			return static_cast<float>(l.back().y);
		}
		const auto  hi = std::upper_bound(l.begin(), l.end(), x, [](int v, const Point& p) {
            return v < p.x;
        });
		const auto  lo = hi - 1;
		const float f  = static_cast<float>(x - lo->x) / static_cast<float>(hi->x - lo->x);
		return static_cast<float>(lo->y) + f * static_cast<float>(hi->y - lo->y);
	}

	bool Is_north(const Data& data, int map, int tx, int ty) {
		return map == 0 && !data.line.empty() && static_cast<float>(ty) <= Line_y(data, tx);
	}

	int Day_of_year(const Data& data, int day) {
		const int year = data.year_days();
		return ((day + data.start_day) % year + year) % year;
	}

	Season Season_of(const Data& data, int day_of_year) {
		return static_cast<Season>(std::clamp(day_of_year / data.season_days, 0, season_count - 1));
	}

	State At(const Data& data, int day, int hour, int minute, int map, int tx, int ty) {
		State s;
		s.day_of_year      = Day_of_year(data, day);
		s.season           = Season_of(data, s.day_of_year);
		s.season_day       = s.day_of_year % data.season_days;
		s.year             = (day + data.start_day) / data.year_days();
		s.north            = Is_north(data, map, tx, ty);
		s.world            = map == 0;
		s.climate_season   = s.north ? Season::winter : s.season;
		const float* table = s.north ? data.north : data.south;
		// Between the middles of the seasons the temperature eases with a cosine, so it has no corners.
		const float hours = static_cast<float>(hour) + static_cast<float>(minute) / 60.0f;
		const float t     = static_cast<float>(s.day_of_year) + hours / 24.0f - static_cast<float>(data.season_days) / 2.0f;
		const float year  = static_cast<float>(data.year_days());
		const float u     = (t < 0.0f ? t + year : t) / static_cast<float>(data.season_days);
		const int   i     = static_cast<int>(std::floor(u));
		const float f     = u - static_cast<float>(i);
		const float ease  = (1.0f - static_cast<float>(std::cos(pi * f))) / 2.0f;
		const float mean  = table[i % season_count] + (table[(i + 1) % season_count] - table[i % season_count]) * ease;
		// Coldest at 04:00, warmest at 16:00.
		const float daily = -static_cast<float>(std::cos(2.0 * pi * (hours - 4.0f) / 24.0f)) * data.swing / 2.0f;
		s.temperature     = mean + daily;
		return s;
	}

	Look Look_for(const Data& data, const State& state) {
		Look out;
		if (!state.world) {
			return out;
		}
		const Grade_row& row = data.grade[static_cast<int>(state.climate_season)];
		if (row.look.empty()) {
			return out;
		}
		out.name     = row.look;
		out.strength = row.percent;
		if (state.north) {
			out.strength = row.percent * data.north_strength[static_cast<int>(state.season)] / 100;
		}
		return out;
	}
}    // namespace Seasons
