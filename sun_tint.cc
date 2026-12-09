/*
 *  sun_tint.cc - The colour of the sun through the day (pure functions).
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
#include "sun_tint.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <istream>
#include <map>
#include <sstream>

namespace Sun_tint {
	constexpr static float weight_r = 0.299f;
	constexpr static float weight_g = 0.587f;
	constexpr static float weight_b = 0.114f;

	static std::string describe(int line, const std::string& what) {
		return "line " + std::to_string(line) + ": " + what;
	}

	Ramp load(std::istream& in, std::vector<std::string>* warnings) {
		Ramp        ramp;
		std::string text;
		int         line = 0;
		auto        warn = [&](const std::string& what) {
            if (warnings) {
                warnings->push_back(describe(line, what));
            }
		};
		while (std::getline(in, text)) {
			line++;
			if (const auto hash = text.find('#'); hash != std::string::npos) {
				text.erase(hash);
			}
			std::istringstream words(text);
			std::string        kind;
			if (!(words >> kind)) {
				continue;
			}
			std::map<std::string, float> values;
			std::string                  word;
			bool                         ok = true;
			while (words >> word) {
				const auto eq  = word.find('=');
				char*      end = nullptr;
				if (eq == std::string::npos || eq == 0) {
					ok = false;
					break;
				}
				const std::string value = word.substr(eq + 1);
				const float       v     = std::strtof(value.c_str(), &end);
				if (value.empty() || *end != '\0' || !std::isfinite(v)) {
					ok = false;
					break;
				}
				values[word.substr(0, eq)] = v;
			}
			if (!ok) {
				warn("cannot read '" + word + "'");
				continue;
			}
			if (kind == "sun" || kind == "shade") {
				if (!values.count("hour") || !values.count("r") || !values.count("g") || !values.count("b")) {
					warn(kind + " needs hour, r, g and b");
					continue;
				}
				const float hour = values["hour"];
				if (hour < 0.0f || hour >= 24.0f) {
					warn("hour is 0 to 23");
					continue;
				}
				Row row;
				row.hour     = hour;
				row.colour.r = std::clamp(values["r"], 10.0f, 300.0f) / 100.0f;
				row.colour.g = std::clamp(values["g"], 10.0f, 300.0f) / 100.0f;
				row.colour.b = std::clamp(values["b"], 10.0f, 300.0f) / 100.0f;
				(kind == "sun" ? ramp.sun : ramp.shade).push_back(row);
			} else if (kind == "overcast" || kind == "fog") {
				if (!values.count("keep")) {
					warn(kind + " needs keep");
					continue;
				}
				const float keep                                     = std::clamp(values["keep"], 0.0f, 100.0f) / 100.0f;
				(kind == "fog" ? ramp.fog_keep : ramp.overcast_keep) = keep;
			} else {
				warn("unknown row '" + kind + "'");
			}
		}
		auto by_hour = [](const Row& a, const Row& b) {
			return a.hour < b.hour;
		};
		std::stable_sort(ramp.sun.begin(), ramp.sun.end(), by_hour);
		std::stable_sort(ramp.shade.begin(), ramp.shade.end(), by_hour);
		return ramp;
	}

	Rgb mix(const Rgb& a, const Rgb& b, float t) {
		return Rgb{a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t};
	}

	Rgb sample(const std::vector<Row>& rows, int hour, int minute) {
		if (rows.empty()) {
			return Rgb{};
		}
		const float t = static_cast<float>(hour) + static_cast<float>(minute) / 60.0f;
		// The last row at or before t, and the first after it, round the clock.
		size_t next = 0;
		while (next < rows.size() && rows[next].hour <= t) {
			next++;
		}
		const Row& after  = rows[next % rows.size()];
		const Row& before = rows[(next + rows.size() - 1) % rows.size()];
		float      from   = before.hour;
		float      to     = after.hour;
		float      at     = t;
		if (from > at) {
			from -= 24.0f;    // Before the first row: from the last row of yesterday.
		}
		if (to <= from) {
			to += 24.0f;
		}
		if (at < from) {
			at += 24.0f;
		}
		const float span = to - from;
		return mix(before.colour, after.colour, span > 0.0f ? std::clamp((at - from) / span, 0.0f, 1.0f) : 0.0f);
	}

	Rgb finish(const Rgb& c, float strength, float keep) {
		const float k = std::clamp(strength, 0.0f, 1.0f) * std::clamp(keep, 0.0f, 1.0f);
		Rgb         s{1.0f + (c.r - 1.0f) * k, 1.0f + (c.g - 1.0f) * k, 1.0f + (c.b - 1.0f) * k};
		const float y = weight_r * s.r + weight_g * s.g + weight_b * s.b;
		if (y > 0.0f) {
			s.r /= y;
			s.g /= y;
			s.b /= y;
		}
		return s;
	}

	Rgb tint_at(const Ramp& ramp, bool shade, int hour, int minute, float strength, bool overcast, bool fog) {
		const std::vector<Row>& rows = shade && !ramp.shade.empty() ? ramp.shade : ramp.sun;
		float                   keep = 1.0f;
		if (overcast) {
			keep = std::min(keep, ramp.overcast_keep);
		}
		if (fog) {
			keep = std::min(keep, ramp.fog_keep);
		}
		return finish(sample(rows, hour, minute), strength, keep);
	}

	void apply_palette(const uint8_t* in768, const Rgb& c, uint8_t* out768) {
		out768[0] = in768[0];
		out768[1] = in768[1];
		out768[2] = in768[2];
		// The palette's own luminance (entries 1 to 254, as the clock sums it) is
		// kept: a saturated palette would otherwise change with the tint.
		auto total = [](const uint8_t* p) {
			long sum = 0;
			for (int i = 1; i < 255; i++) {
				sum += 299 * p[3 * i] + 587 * p[3 * i + 1] + 114 * p[3 * i + 2];
			}
			return sum;
		};
		const long want    = total(in768);
		float      gain[3] = {c.r, c.g, c.b};
		for (int pass = 0; pass < 3; pass++) {
			for (int i = 3; i < 768; i++) {
				const float v = static_cast<float>(in768[i]) * gain[i % 3];
				out768[i]     = static_cast<uint8_t>(std::clamp(static_cast<int>(std::lround(v)), 0, 63));
			}
			const long got = total(out768);
			if (got <= 0 || want <= 0 || std::labs(got - want) * 1000 <= want) {
				break;
			}
			const float k = static_cast<float>(want) / static_cast<float>(got);
			for (float& g : gain) {
				g *= k;
			}
		}
	}

	void to_fixed(const Rgb& c, int out[3]) {
		out[0] = std::clamp(static_cast<int>(std::lround(c.r * 256.0f)), 0, 1024);
		out[1] = std::clamp(static_cast<int>(std::lround(c.g * 256.0f)), 0, 1024);
		out[2] = std::clamp(static_cast<int>(std::lround(c.b * 256.0f)), 0, 1024);
	}
}    // namespace Sun_tint
