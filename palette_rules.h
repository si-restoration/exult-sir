/*
 *  palette_rules.h - Data-driven palette rules for mods.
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
#ifndef PALETTE_RULES_H
#define PALETTE_RULES_H

#include <functional>
#include <iosfwd>
#include <string>
#include <vector>

/*
 *  A mod can ship <PATCH>/palette_rules.txt to choose which palette the game
 *  clock loads for a given slot (day, night, overcast, ...), depending on the
 *  hour, map, region, a global flag, a usecode "mood" and the weather.
 *  This is plain data and a pure function: no SDL and no game state.
 *  See docs/palette_rules.md.
 */
namespace Palette_rules {
	// Slots are the clock's palette numbers (see palette.h).
	constexpr int slot_any = -1;

	// A palette choice is a palettes.flx index, or a blend of two indices
	// packed into one int (flag bit, A in bits 16-23, B in bits 8-15, percent
	// of B in bits 0-6), so it can travel through Palette::set unchanged.
	constexpr int mix_flag = 1 << 24;

	constexpr int make_mix(int a, int b, int pct) {
		return mix_flag | (a << 16) | (b << 8) | pct;
	}

	constexpr bool is_mix(int choice) {
		return (choice & mix_flag) != 0;
	}

	constexpr int mix_a(int choice) {
		return (choice >> 16) & 0xff;
	}

	constexpr int mix_b(int choice) {
		return (choice >> 8) & 0xff;
	}

	constexpr int mix_pct(int choice) {
		return choice & 0x7f;
	}

	// Weather as the clock knows it.
	enum Weather {
		weather_any      = -1,
		weather_clear    = 0,
		weather_overcast = 1,
		weather_fog      = 2
	};

	struct Rule {
		int  slot       = slot_any;
		int  palette    = 0;     // Index or packed mix.
		int  hour_from  = -1;    // -1: any hour.
		int  hour_to    = -1;
		int  map        = -1;    // -1: any map.
		bool has_region = false;
		int  x0 = 0, y0 = 0, x1 = 0, y1 = 0;    // Tiles, inclusive.
		int  flag       = -1;                   // -1: none.
		bool flag_clear = false;                // "!n": the flag must be clear.
		int  mood       = -1;                   // -1: any mood.
		int  weather    = weather_any;
		int  fade       = 0;    // Game minutes.
		int  dim        = 0;    // Percent. Read for later use, ignored here.
	};

	struct Context {
		int                      hour    = 0;    // 0-23.
		int                      map     = 0;
		int                      tx      = 0;    // Avatar tile.
		int                      ty      = 0;
		int                      mood    = 0;    // 0: none.
		int                      weather = weather_clear;
		std::function<bool(int)> flag;    // Global flag state; may be empty (all clear).
	};

	struct Result {
		bool matched = false;
		int  palette = 0;    // Only meaningful if matched.
		int  fade    = 0;
		int  dim     = 0;
	};

	class Rules {
		std::vector<Rule> rules;

	public:
		// Reads a rule file. Bad lines are skipped and described in
		// 'warnings' (when given). Returns the number of rules kept.
		size_t load(std::istream& in, std::vector<std::string>* warnings = nullptr);

		bool empty() const {
			return rules.empty();
		}

		size_t size() const {
			return rules.size();
		}

		void clear() {
			rules.clear();
		}

		const std::vector<Rule>& get_rules() const {
			return rules;
		}

		// The last matching rule wins. No match: not matched, i.e. stock.
		Result resolve(const Context& ctx, int slot) const;
	};

	// Parses one line. Returns false (and a reason in 'err') on a bad line;
	// blank and comment lines return false with an empty 'err'.
	bool parse_line(const std::string& line, Rule& out, std::string& err);
	// True if 'hour' is in from-to (inclusive, wraps past midnight).
	bool hour_in_range(int hour, int from, int to);
}    // namespace Palette_rules

#endif
