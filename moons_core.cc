/*
 *  moons_core.cc - Moon phases and positions from the game clock (pure functions).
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
#include "moons_core.h"

#include <cmath>
#include <cstdlib>
#include <sstream>

namespace Moons {
	constexpr double pi = 3.14159265358979323846;

	static bool Number(std::istringstream& words, float& v) {
		std::string word;
		if (!(words >> word)) {
			return false;
		}
		char* end = nullptr;
		v         = std::strtof(word.c_str(), &end);
		return !word.empty() && *end == '\0' && std::isfinite(v);
	}

	bool Parse(const std::string& text, Data& out, std::string* error) {
		Data               data;
		std::istringstream lines(text);
		std::string        line;
		int                number = 0;
		auto               fail   = [&](const std::string& why) {
            out = Data();
            if (error) {
                *error = "MOONS: ignored, line " + std::to_string(number) + ": " + why;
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
			if (kind == "moon") {
				Moon_def m;
				float    v[8];
				if (!(words >> m.name)) {
					return fail("moon needs a name");
				}
				for (float& f : v) {
					if (!Number(words, f)) {
						return fail("moon wants NAME CYCLE_DAYS OFFSET_DAYS PHASES STRENGTH R G B TILT");
					}
				}
				if (words >> extra) {
					return fail("too many values on a moon row");
				}
				if (v[0] < 1.0f || v[0] > 1000.0f) {
					return fail("cycle_days must be 1 to 1000");
				}
				if (v[2] < 2.0f || v[2] > 64.0f || v[2] != std::floor(v[2])) {
					return fail("phases must be a whole number, 2 to 64");
				}
				if (v[3] < 0.0f || v[3] > 400.0f) {
					return fail("strength must be 0 to 400");
				}
				for (int i = 4; i < 7; i++) {
					if (v[i] < 0.0f || v[i] > 255.0f) {
						return fail("colour values are 0 to 255");
					}
				}
				m.cycle_days  = v[0];
				m.offset_days = v[1];
				m.phases      = static_cast<int>(v[2]);
				m.strength    = v[3];
				m.r           = static_cast<uint8_t>(v[4]);
				m.g           = static_cast<uint8_t>(v[5]);
				m.b           = static_cast<uint8_t>(v[6]);
				m.tilt_deg    = v[7];
				data.moons.push_back(m);
			} else if (kind == "full_transit" || kind == "arc") {
				float v = 0.0f;
				if (!Number(words, v) || (words >> extra)) {
					return fail(kind + " wants one number");
				}
				if (kind == "arc") {
					if (v < 1.0f || v > 24.0f) {
						return fail("arc must be 1 to 24 hours");
					}
					data.arc_hours = v;
				} else {
					if (v < 0.0f || v >= 24.0f) {
						return fail("full_transit must be 0 to 24 hours");
					}
					data.full_transit_hour = v;
				}
			} else {
				return fail("unknown row '" + kind + "'");
			}
		}
		out = data;
		return true;
	}

	int Phase(const Moon_def& moon, int day) {
		const double cycles
				= (static_cast<double>(day) + static_cast<double>(moon.offset_days)) / static_cast<double>(moon.cycle_days);
		const double frac  = cycles - std::floor(cycles);
		const int    phase = static_cast<int>(std::floor(frac * moon.phases + 1e-9));
		return phase % moon.phases;
	}

	Moon_state State(const Data& data, const Moon_def& moon, int day, int hour, int minute) {
		Moon_state s;
		s.phase               = Phase(moon, day);
		const double fraction = static_cast<double>(s.phase) / static_cast<double>(moon.phases);
		s.illum               = static_cast<float>((1.0 - std::cos(2.0 * pi * fraction)) * 0.5);
		double transit        = static_cast<double>(data.full_transit_hour) + 24.0 * (fraction - 0.5);
		transit -= 24.0 * std::floor(transit / 24.0);
		s.transit_hour = static_cast<float>(transit);
		// Hours since it rose, round the clock.
		const double now = static_cast<double>(hour) + static_cast<double>(minute) / 60.0;
		double       t   = now - (transit - static_cast<double>(data.arc_hours) * 0.5);
		t -= 24.0 * std::floor(t / 24.0);
		if (t < static_cast<double>(data.arc_hours)) {
			const double a = pi * t / static_cast<double>(data.arc_hours);
			s.up           = static_cast<float>(std::sin(a));
			// East at rising, west at setting, as the sun's; the tilt turns it about the vertical.
			const double ux   = std::cos(a);
			const double uy   = -std::sin(a);
			const double tilt = static_cast<double>(moon.tilt_deg) * pi / 180.0;
			const double dx   = ux * std::cos(tilt) - uy * std::sin(tilt);
			const double dy   = ux * std::sin(tilt) + uy * std::cos(tilt);
			const double len  = std::hypot(dx, dy);
			s.dir_x           = static_cast<float>(len > 1e-9 ? dx / len : 0.0);
			s.dir_y           = static_cast<float>(len > 1e-9 ? dy / len : 0.0);
			s.elevation       = static_cast<float>(0.17 + 0.71 * static_cast<double>(s.up));
		}
		return s;
	}

	std::vector<Moon_state> States(const Data& data, int day, int hour, int minute) {
		std::vector<Moon_state> out;
		out.reserve(data.moons.size());
		for (const Moon_def& m : data.moons) {
			out.push_back(State(data, m, day, hour, minute));
		}
		return out;
	}
}    // namespace Moons
