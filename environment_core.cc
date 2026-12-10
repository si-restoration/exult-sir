/*
 *  environment_core.cc - Environment foundation, the pure parts.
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
#include "environment_core.h"

#include <algorithm>
#include <cstdlib>
#include <sstream>

namespace Environment_core {
	namespace {
		constexpr const char* material_names[] = {"unknown", "stone",  "mud",   "wood",   "snow", "water", "grass",
												  "roof",    "leaves", "glass", "person", "sand", "ice",   "metal"};
		static_assert(sizeof(material_names) / sizeof(material_names[0]) == static_cast<size_t>(Material::count));
		constexpr const char* facing_names[] = {"any", "north", "east", "south", "west"};
		constexpr int         all_frames     = 63;

		int Key(int shape, int frame) {
			return (shape << 6) | (frame < 0 ? all_frames : (frame & 31));
		}

		bool Number(const std::string& text, int lo, int hi, int& out) {
			if (text.empty()) {
				return false;
			}
			char*      end = nullptr;
			const long v   = std::strtol(text.c_str(), &end, 10);
			if (*end != 0 || v < lo || v > hi) {
				return false;
			}
			out = static_cast<int>(v);
			return true;
		}

		bool Seconds(const std::string& text, float& out) {
			char*       end = nullptr;
			const float v   = std::strtof(text.c_str(), &end);
			if (text.empty() || *end != 0 || !(v >= 1.0f && v <= 36000.0f)) {
				return false;
			}
			out = v;
			return true;
		}

		bool Frame(const std::string& text, int& out) {
			if (text == "*") {
				out = -1;
				return true;
			}
			return Number(text, 0, 255, out);
		}
	}    // namespace

	const char* Material_name(Material m) {
		const auto i = static_cast<size_t>(m);
		return i < static_cast<size_t>(Material::count) ? material_names[i] : "unknown";
	}

	bool Material_from_name(const std::string& name, Material& out) {
		for (size_t i = 1; i < static_cast<size_t>(Material::count); i++) {
			if (name == material_names[i]) {
				out = static_cast<Material>(i);
				return true;
			}
		}
		return false;
	}

	const char* Facing_name(Facing f) {
		const auto i = static_cast<size_t>(f);
		return i < 5 ? facing_names[i] : "any";
	}

	bool Parse(const std::string& text, Data& out, std::string* error) {
		out = Data();
		std::istringstream in(text);
		std::string        line;
		int                number = 0;
		auto               fail   = [&](const std::string& why) {
            if (error) {
                *error = "line " + std::to_string(number) + ": " + why;
            }
            out = Data();
            return false;
		};
		while (std::getline(in, line)) {
			number++;
			if (const auto hash = line.find('#'); hash != std::string::npos) {
				line.erase(hash);
			}
			std::istringstream       words(line);
			std::vector<std::string> w;
			for (std::string word; words >> word;) {
				w.push_back(word);
			}
			if (w.empty()) {
				continue;
			}
			const std::string& cmd = w[0];
			if (cmd == "fade_tiles") {
				if (w.size() != 2 || !Number(w[1], 0, max_fade_tiles, out.fade_tiles)) {
					return fail("fade_tiles wants 0 to " + std::to_string(max_fade_tiles));
				}
			} else if (cmd == "snow_fill" || cmd == "snow_melt" || cmd == "wet_fill" || cmd == "wet_dry") {
				float* field = cmd == "snow_fill"   ? &out.rates.snow_fill_s
							   : cmd == "snow_melt" ? &out.rates.snow_melt_s
							   : cmd == "wet_fill"  ? &out.rates.wet_fill_s
													: &out.rates.wet_dry_s;
				if (w.size() != 2 || !Seconds(w[1], *field)) {
					return fail(cmd + " wants seconds, 1 to 36000");
				}
			} else if (cmd == "region") {
				Region r;
				if ((w.size() != 7 && w.size() != 8) || !Number(w[1], 0, 255, r.map) || !Number(w[2], 0, 3071, r.x0)
					|| !Number(w[3], 0, 3071, r.y0) || !Number(w[4], 0, 3071, r.x1) || !Number(w[5], 0, 3071, r.y1)) {
					return fail("region wants MAP X0 Y0 X1 Y1 NAME [FROM-TO]");
				}
				if (r.x1 < r.x0 || r.y1 < r.y0) {
					return fail("region corners are reversed");
				}
				r.name = w[6];
				if (w.size() == 8) {
					const auto dash = w[7].find('-');
					if (dash == std::string::npos || !Number(w[7].substr(0, dash), 0, 23, r.from)
						|| !Number(w[7].substr(dash + 1), 0, 23, r.to)) {
						return fail("region hours are FROM-TO, 0 to 23");
					}
					r.timed = r.from != r.to;
				}
				out.regions.push_back(r);
			} else if (cmd == "window") {
				Window_row row;
				int        r = 0, g = 0, b = 0;
				if ((w.size() != 7 && w.size() != 8) || !Number(w[1], 0, 0xFFFF, row.shape) || !Frame(w[2], row.frame)
					|| !Number(w[4], 0, 255, r) || !Number(w[5], 0, 255, g) || !Number(w[6], 0, 255, b)
					|| (w.size() == 8 && !Number(w[7], 0, 100, row.strength))) {
					return fail("window wants SHAPE FRAME FACING R G B [STRENGTH]");
				}
				bool known = false;
				for (size_t i = 0; i < 5; i++) {
					if (w[3] == facing_names[i]) {
						row.facing = static_cast<Facing>(i);
						known      = true;
					}
				}
				if (!known) {
					return fail("window facing is north, east, south, west or any");
				}
				row.r = static_cast<uint8_t>(r);
				row.g = static_cast<uint8_t>(g);
				row.b = static_cast<uint8_t>(b);
				out.windows.push_back(row);
				out.window_index[Key(row.shape, row.frame)] = row;
			} else if (cmd == "material") {
				Material m     = Material::unknown;
				int      shape = 0, frame = -1;
				if (w.size() != 4 || !Material_from_name(w[1], m) || !Number(w[2], 0, 0xFFFF, shape) || !Frame(w[3], frame)) {
					return fail("material wants CLASS SHAPE FRAME with a known class");
				}
				out.materials[Key(shape, frame)] = m;
				out.material_rows++;
			} else {
				return fail("unknown entry " + cmd);
			}
		}
		return true;
	}

	const Region* Region_at(const Data& data, int map, int tx, int ty, int hour) {
		for (const Region& r : data.regions) {
			if (r.map != map || tx < r.x0 || tx > r.x1 || ty < r.y0 || ty > r.y1) {
				continue;
			}
			if (r.timed) {
				const bool in = r.from < r.to ? (hour >= r.from && hour < r.to) : (hour >= r.from || hour < r.to);
				if (!in) {
					continue;
				}
			}
			return &r;
		}
		return nullptr;
	}

	const Window_row* Window_for(const Data& data, int shape, int frame) {
		auto it = data.window_index.find(Key(shape, frame));
		if (it == data.window_index.end()) {
			it = data.window_index.find(Key(shape, -1));
		}
		return it == data.window_index.end() ? nullptr : &it->second;
	}

	Material Material_for(const Data& data, int shape, int frame) {
		auto it = data.materials.find(Key(shape, frame));
		if (it == data.materials.end()) {
			it = data.materials.find(Key(shape, -1));
		}
		return it == data.materials.end() ? Material::unknown : it->second;
	}

	void Classify_columns(const Cells& cells, const Roof_params& params, std::vector<uint8_t>& out) {
		const size_t n = static_cast<size_t>(std::max(cells.sx, 0)) * static_cast<size_t>(std::max(cells.sy, 0));
		out.assign(n, 0);
		if (!cells.rg || n == 0) {
			return;
		}
		for (int y = 0; y < cells.sy; y++) {
			for (int x = 0; x < cells.sx; x++) {
				uint8_t bits        = 0;
				bool    clear_below = false;
				for (int z = 0; z < cells.sz; z++) {
					const uint8_t* cell = cells.rg + ((static_cast<size_t>(z) * cells.sy + y) * cells.sx + x) * 2;
					if (cell[0] < params.threshold) {
						clear_below = true;
						continue;
					}
					if (cell[1] & cell_flag_canopy) {
						bits |= col_canopy;
					} else if (cell[1] & (cell_flag_roof | cell_flag_floor)) {
						bits |= col_roof;
					} else if (clear_below && z >= params.min_ceiling_lift) {
						bits |= col_ceiling;
					}
				}
				out[static_cast<size_t>(y) * cells.sx + x] = bits;
			}
		}
	}

	bool Drop_shown(uint8_t shelter, uint32_t drop_key) {
		if (shelter == 0) {
			return true;
		}
		if (shelter == 255) {
			return false;
		}
		// A 32 bit integer mix (the finaliser of murmur3), so near keys do not give near results.
		uint32_t h = drop_key;
		h ^= h >> 16;
		h *= 0x85ebca6bU;
		h ^= h >> 13;
		h *= 0xc2b2ae35U;
		h ^= h >> 16;
		return (h & 255U) >= shelter;
	}

	void Drop_tile(int abs_px, int abs_py, int& tx, int& ty) {
		// Pixels are never negative in the world, but floor anyway so a stray value stays on its own side of tile 0.
		tx = abs_px >= 0 ? abs_px / 8 : -((7 - abs_px) / 8);
		ty = abs_py >= 0 ? abs_py / 8 : -((7 - abs_py) / 8);
	}

	void Fade_shelter(const std::vector<uint8_t>& columns, int sx, int sy, int radius, std::vector<uint8_t>& soft) {
		const size_t n = static_cast<size_t>(std::max(sx, 0)) * static_cast<size_t>(std::max(sy, 0));
		soft.assign(n, 0);
		if (n == 0 || columns.size() < n) {
			return;
		}
		radius = std::clamp(radius, 0, max_fade_tiles);
		if (radius == 0) {
			for (size_t i = 0; i < n; i++) {
				soft[i] = (columns[i] & col_shelter) ? 255 : 0;
			}
			return;
		}
		// Integral image of the sheltered tiles, one row and column larger.
		const size_t          w = static_cast<size_t>(sx) + 1;
		std::vector<uint32_t> sum(w * (static_cast<size_t>(sy) + 1), 0);
		for (int y = 0; y < sy; y++) {
			uint32_t row = 0;
			for (int x = 0; x < sx; x++) {
				row += (columns[static_cast<size_t>(y) * sx + x] & col_shelter) ? 1 : 0;
				sum[(static_cast<size_t>(y) + 1) * w + x + 1] = sum[static_cast<size_t>(y) * w + x + 1] + row;
			}
		}
		const uint32_t area = static_cast<uint32_t>((2 * radius + 1) * (2 * radius + 1));
		for (int y = 0; y < sy; y++) {
			const int y0 = std::max(y - radius, 0);
			const int y1 = std::min(y + radius + 1, sy);
			for (int x = 0; x < sx; x++) {
				const int      x0    = std::max(x - radius, 0);
				const int      x1    = std::min(x + radius + 1, sx);
				const uint32_t count = sum[static_cast<size_t>(y1) * w + x1] + sum[static_cast<size_t>(y0) * w + x0]
									   - sum[static_cast<size_t>(y0) * w + x1] - sum[static_cast<size_t>(y1) * w + x0];
				soft[static_cast<size_t>(y) * sx + x] = static_cast<uint8_t>((count * 255 + area / 2) / area);
			}
		}
	}

	void Weather_step(Weather_state& state, const Weather_input& in, const Rates& rates, float seconds) {
		state.raining = in.rain;
		state.snowing = in.snow;
		state.fog     = in.fog;
		state.wind    = std::clamp(in.wind, 0, 200);
		if (!(seconds > 0.0f)) {
			return;
		}
		seconds = std::min(seconds, 3600.0f);
		if (in.snow) {
			state.snow += seconds / rates.snow_fill_s;
		} else {
			state.snow -= seconds / rates.snow_melt_s;
		}
		if (in.rain) {
			state.wet += seconds / rates.wet_fill_s;
			state.snow -= seconds / rates.snow_melt_s;
		} else {
			state.wet -= seconds / rates.wet_dry_s;
		}
		state.snow = std::clamp(state.snow, 0.0f, 1.0f);
		state.wet  = std::clamp(state.wet, 0.0f, 1.0f);
	}
}    // namespace Environment_core
