/*
 *  palette_rules.cc - Data-driven palette rules for mods.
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

#include "palette_rules.h"

#include <cstdlib>
#include <istream>
#include <sstream>

namespace Palette_rules {

	namespace {
		bool parse_int(const std::string& s, int& out) {
			if (s.empty()) {
				return false;
			}
			char*      end = nullptr;
			const long v   = strtol(s.c_str(), &end, 0);
			if (*end != '\0' || v < -0x7fffffffL || v > 0x7fffffffL) {
				return false;
			}
			out = static_cast<int>(v);
			return true;
		}

		std::vector<std::string> split(const std::string& s, char sep) {
			std::vector<std::string> parts;
			std::string              cur;
			for (const char c : s) {
				if (c == sep) {
					parts.push_back(cur);
					cur.clear();
				} else {
					cur += c;
				}
			}
			parts.push_back(cur);
			return parts;
		}

		bool parse_slot(const std::string& v, int& slot) {
			if (v == "*") {
				slot = slot_any;
			} else if (v == "day") {
				slot = 0;
			} else if (v == "dawn" || v == "dusk") {
				slot = 1;    // The engine uses one palette for both.
			} else if (v == "night") {
				slot = 2;
			} else if (v == "overcast") {
				slot = 4;
			} else if (v == "fog") {
				slot = 5;
			} else {
				return false;
			}
			return true;
		}

		bool parse_palette(const std::string& v, int& choice) {
			if (v.compare(0, 4, "mix:") == 0) {
				const auto parts = split(v.substr(4), ':');
				int        a, b, pct;
				if (parts.size() != 3 || !parse_int(parts[0], a) || !parse_int(parts[1], b) || !parse_int(parts[2], pct) || a < 0
					|| a > 255 || b < 0 || b > 255 || pct < 0 || pct > 100) {
					return false;
				}
				// The endpoints are plain palettes.
				choice = pct == 0 ? a : (pct == 100 ? b : make_mix(a, b, pct));
				return true;
			}
			return parse_int(v, choice) && choice >= 0 && choice <= 255;
		}
	}    // namespace

	bool hour_in_range(int hour, int from, int to) {
		if (from < 0 || to < 0) {
			return true;
		}
		return from <= to ? (hour >= from && hour <= to) : (hour >= from || hour <= to);
	}

	bool parse_line(const std::string& line_in, Rule& out, std::string& err) {
		err.clear();
		std::string        line = line_in.substr(0, line_in.find('#'));
		std::istringstream words(line);
		std::string        word;
		Rule               r;
		bool               any = false, have_palette = false;
		while (words >> word) {
			any             = true;
			const size_t eq = word.find('=');
			if (eq == std::string::npos || eq == 0) {
				err = "expected key=value, got '" + word + "'";
				return false;
			}
			const std::string key = word.substr(0, eq);
			const std::string val = word.substr(eq + 1);
			bool              ok  = true;
			if (key == "slot") {
				ok = parse_slot(val, r.slot);
			} else if (key == "palette") {
				ok           = parse_palette(val, r.palette);
				have_palette = ok;
			} else if (key == "hours") {
				const auto p = split(val, '-');
				ok           = p.size() == 2 && parse_int(p[0], r.hour_from) && parse_int(p[1], r.hour_to) && r.hour_from >= 0
					 && r.hour_from <= 23 && r.hour_to >= 0 && r.hour_to <= 23;
			} else if (key == "map") {
				ok = parse_int(val, r.map) && r.map >= 0;
			} else if (key == "region") {
				const auto p = split(val, ',');
				ok           = p.size() == 4 && parse_int(p[0], r.x0) && parse_int(p[1], r.y0) && parse_int(p[2], r.x1)
					 && parse_int(p[3], r.y1) && r.x0 <= r.x1 && r.y0 <= r.y1;
				r.has_region = ok;
			} else if (key == "flag") {
				if (!val.empty() && val[0] == '!') {
					r.flag_clear = true;
					ok           = parse_int(val.substr(1), r.flag);
				} else {
					ok = parse_int(val, r.flag);
				}
				ok = ok && r.flag >= 0;
			} else if (key == "mood") {
				ok = parse_int(val, r.mood) && r.mood >= 0 && r.mood <= 255;
			} else if (key == "weather") {
				if (val == "any") {
					r.weather = weather_any;
				} else if (val == "clear") {
					r.weather = weather_clear;
				} else if (val == "overcast") {
					r.weather = weather_overcast;
				} else if (val == "fog") {
					r.weather = weather_fog;
				} else {
					ok = false;
				}
			} else if (key == "fade") {
				ok = parse_int(val, r.fade) && r.fade >= 0 && r.fade <= 1440;
			} else if (key == "dim") {
				ok = parse_int(val, r.dim) && r.dim >= 0 && r.dim <= 100;
			} else {
				err = "unknown key '" + key + "'";
				return false;
			}
			if (!ok) {
				err = "bad value for '" + key + "': '" + val + "'";
				return false;
			}
		}
		if (!any) {
			return false;    // Blank or comment.
		}
		if (!have_palette) {
			err = "no palette=";
			return false;
		}
		out = r;
		return true;
	}

	size_t Rules::load(std::istream& in, std::vector<std::string>* warnings) {
		rules.clear();
		std::string line;
		int         lineno = 0;
		while (std::getline(in, line)) {
			++lineno;
			if (!line.empty() && line.back() == '\r') {
				line.pop_back();
			}
			Rule        r;
			std::string err;
			if (parse_line(line, r, err)) {
				rules.push_back(r);
			} else if (!err.empty() && warnings) {
				warnings->push_back("line " + std::to_string(lineno) + ": " + err);
			}
		}
		return rules.size();
	}

	Result Rules::resolve(const Context& ctx, int slot) const {
		Result res;
		for (const Rule& r : rules) {    // Last match wins.
			if (r.slot != slot_any && r.slot != slot) {
				continue;
			}
			if (r.slot == slot_any && slot != 0 && slot != 1 && slot != 2 && slot != 4 && slot != 5) {
				continue;    // '*' covers the clock's time and weather slots only.
			}
			if (!hour_in_range(ctx.hour, r.hour_from, r.hour_to)) {
				continue;
			}
			if (r.map >= 0 && r.map != ctx.map) {
				continue;
			}
			if (r.has_region && (ctx.tx < r.x0 || ctx.tx > r.x1 || ctx.ty < r.y0 || ctx.ty > r.y1)) {
				continue;
			}
			if (r.flag >= 0) {
				const bool set = ctx.flag && ctx.flag(r.flag);
				if (set == r.flag_clear) {
					continue;
				}
			}
			if (r.mood >= 0 && r.mood != ctx.mood) {
				continue;
			}
			if (r.weather != weather_any && r.weather != ctx.weather) {
				continue;
			}
			res.matched = true;
			res.palette = r.palette;
			res.fade    = r.fade;
			res.dim     = r.dim;
		}
		return res;
	}

}    // namespace Palette_rules
