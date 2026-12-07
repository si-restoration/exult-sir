/*
 *  smoothzoom_core.cc - The pure parts of the smooth camera zoom.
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

#include "smoothzoom_core.h"

#include <algorithm>
#include <cmath>
#include <sstream>

namespace Smooth_zoom_core {
	namespace {
		bool Fail(Data& out, std::string* error, int line, const char* what) {
			out = Data();
			if (error) {
				*error = "line " + std::to_string(line) + ": " + what;
			}
			return false;
		}
	}    // namespace

	bool Parse(const std::string& text, Data& out, std::string* error) {
		Data               data;
		std::istringstream in(text);
		std::string        line;
		int                number = 0;
		while (std::getline(in, line)) {
			number++;
			const auto hash = line.find('#');
			if (hash != std::string::npos) {
				line.erase(hash);
			}
			std::istringstream ls(line);
			std::string        word;
			if (!(ls >> word)) {
				continue;
			}
			if (word == "ease_ms") {
				int ms = 0;
				if (!(ls >> ms) || ms < 0 || ms > 5000) {
					return Fail(out, error, number, "ease_ms needs 0 to 5000");
				}
				data.ease_ms = ms;
			} else if (word == "zoom_in") {
				float f = 0;
				if (!(ls >> f) || f < 1.0f || f > 3.0f) {
					return Fail(out, error, number, "zoom_in needs 1 to 3");
				}
				data.in = f;
			} else if (word == "zoom_out") {
				float f = 0;
				if (!(ls >> f) || f < 0.5f || f > 1.0f) {
					return Fail(out, error, number, "zoom_out needs 0.5 to 1");
				}
				data.out = f;
			} else if (word == "region") {
				Region      r;
				std::string level;
				if (!(ls >> r.map >> r.x0 >> r.y0 >> r.x1 >> r.y1 >> level) || r.map < 0 || r.x0 > r.x1 || r.y0 > r.y1) {
					return Fail(out, error, number, "region needs MAP X0 Y0 X1 Y1 LEVEL with X0 <= X1 and Y0 <= Y1");
				}
				if (level == "in") {
					r.level = level_in;
				} else if (level == "out") {
					r.level = level_out;
				} else if (level == "normal") {
					r.level = level_normal;
				} else {
					return Fail(out, error, number, "LEVEL is in, normal or out");
				}
				data.regions.push_back(r);
			} else {
				return Fail(out, error, number, "unknown word");
			}
		}
		out = std::move(data);
		return true;
	}

	int Level_at(const Data& data, int map, int tx, int ty) {
		for (const Region& r : data.regions) {
			if (r.map == map && tx >= r.x0 && tx <= r.x1 && ty >= r.y0 && ty <= r.y1) {
				return r.level;
			}
		}
		return level_normal;
	}

	float Level_factor(const Data& data, int level) {
		return level == level_in ? data.in : level == level_out ? data.out : 1.0f;
	}

	float Ease(float t) {
		t = std::clamp(t, 0.0f, 1.0f);
		return t * t * (3.0f - 2.0f * t);
	}

	float Factor_at(float from, float to, float progress) {
		progress = std::clamp(progress, 0.0f, 1.0f);
		if (from == to || from <= 0.0f || to <= 0.0f) {
			return to;
		}
		return std::exp(std::log(from) * (1.0f - progress) + std::log(to) * progress);
	}

	void Area_at(int base_w, int base_h, float factor, int& game_w, int& game_h) {
		const float f    = std::max(factor, 0.1f);
		auto        even = [f](int px) {
            const int g = static_cast<int>(std::lround(static_cast<float>(px) / f));
            return std::max(min_area, g & ~1);
		};
		game_w = even(base_w);
		game_h = even(base_h);
	}
}    // namespace Smooth_zoom_core
