/*
Copyright (C) 2026 The Exult Team

This program is free software; you can redistribute it and/or
modify it under the terms of the GNU General Public License
as published by the Free Software Foundation; either version 2
of the License, or (at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with this program; if not, write to the Free Software
Foundation, Inc., 59 Temple Place - Suite 330, Boston, MA  02111-1307, USA.
*/
#ifdef HAVE_CONFIG_H
#	include <config.h>
#endif
#include "Shortcut_layout.h"

#include <algorithm>
#include <cstdio>

namespace Bar_layout {
	namespace {
		// clang-format off
		const std::vector<Item> items = {
			{"save",      zone_menu, 0xEE5},
			{"options",   zone_menu, 0xEE6},
			{"cheats",    zone_menu, 0xEE7},
			{"map",       zone_game, 0xEE8},
			{"journal",   zone_game, 0xEE9},
			{"inventory", zone_game, 0xEEA},
			{"combat",    zone_game, 0xEEB},
			{"target",    zone_game, 0xEEC},
			{"feed",      zone_game, 0xEED},
			{"watch",     zone_play, 0xEEE},
			{"sextant",   zone_play, 0xEEF},
			{"keyring",   zone_play, 0xEF0},
			{"spellbook", zone_play, 0xEF1},
			{"abacus",    zone_play, 0xEF2},
			{"jawbone",   zone_play, 0xEF3},
		};
		// What each slot holds until the player chooses: the first icons of the zone.
		const char* const defaults[icon_zones][6] = {
			{"save", "options", "cheats", "empty", "empty", "empty"},
			{"map", "journal", "inventory", "combat", "empty", "empty"},
			{"watch", "sextant", "keyring", "spellbook", "abacus", "empty"},
		};
		// clang-format on
		constexpr int slots[icon_zones] = {3, 6, 6};
	}    // namespace

	const std::vector<Item>& catalogue() {
		return items;
	}

	int slot_count(int zone) {
		return zone >= 0 && zone < icon_zones ? slots[zone] : 0;
	}

	const char* zone_name(int zone) {
		static const char* const names[] = {"menu", "game", "play", "quick"};
		return zone >= 0 && zone < zone_count ? names[zone] : "";
	}

	std::vector<std::string> zone_choices(int zone) {
		std::vector<std::string> out;
		for (const auto& it : items) {
			if (it.zone == zone) {
				out.emplace_back(it.id);
			}
		}
		return out;
	}

	std::string default_slot(int zone, int index) {
		if (zone < 0 || zone >= icon_zones || index < 0 || index >= slots[zone]) {
			return "empty";
		}
		return defaults[zone][index];
	}

	std::string game_key(const std::string& game, const char* name) {
		return "config/shortcutbar/" + game + "/" + name;
	}

	std::string slot_key(const std::string& game, int zone, int index) {
		return game_key(game, (std::string(zone_name(zone)) + "_" + std::to_string(index + 1)).c_str());
	}

	std::vector<std::string> resolve_zone(int zone, const std::vector<std::string>& slot_values) {
		std::vector<std::string> out;
		for (const auto& v : slot_values) {
			const auto it = std::find_if(items.begin(), items.end(), [&](const Item& i) {
				return v == i.id && i.zone == zone;
			});
			if (it != items.end() && std::find(out.begin(), out.end(), v) == out.end()) {
				out.push_back(v);
			}
		}
		return out;
	}

	Point clamp_pos(Point p, int w, int h, const Area& a) {
		p.x = std::max(0, std::min(p.x, std::max(0, a.w - w)));
		p.y = std::max(0, std::min(p.y, std::max(0, a.h - h)));
		return p;
	}

	Point default_pos(int w, const Area& a) {
		return {std::max(0, (a.w - w) / 2), 6};
	}

	Point dock_pos(int w, const Area& a) {
		return {std::max(0, (a.w - w) / 2), 0};
	}

	std::string format_pos(Point p) {
		return std::to_string(p.x) + "," + std::to_string(p.y);
	}

	bool parse_pos(const std::string& text, Point& out) {
		int  x     = 0;
		int  y     = 0;
		char extra = 0;
		if (std::sscanf(text.c_str(), "%d,%d%c", &x, &y, &extra) != 2) {
			return false;
		}
		out = {x, y};
		return true;
	}

	std::string pos_key(const std::string& game, const Area& a) {
		return game_key(game, ("pos_" + std::to_string(a.w) + "x" + std::to_string(a.h)).c_str());
	}

	Place place_from(const std::string& value) {
		return value == "dock" ? Place::dock : value == "reset" ? Place::reset : Place::own;
	}

	Flow flow(const int counts[zone_count], const Metrics& m, int max_width) {
		Flow f;
		f.grip         = m.grip;
		const int left = m.pad + m.grip;
		const int wrap = std::max(m.cell + left + m.pad, max_width);
		int       x    = left;
		int       y    = m.pad;
		int       row  = 0;
		int       maxx = left;
		bool      any  = false;
		for (int z = 0; z < zone_count; ++z) {
			if (counts[z] <= 0) {
				continue;
			}
			if (any) {
				x += m.zone_gap;
			}
			// Keep a zone together on one row when it fits on a fresh one.
			const int zone_w = counts[z] * m.cell;
			if (any && x + zone_w + m.pad > wrap && left + zone_w + m.pad <= wrap) {
				++row;
				x = m.pad;
				y += m.cell + m.pad;
			}
			for (int i = 0; i < counts[z]; ++i) {
				if (x + m.cell + m.pad > wrap && x > (row == 0 ? left : m.pad)) {
					++row;
					x = m.pad;
					y += m.cell + m.pad;
				}
				f.cells.push_back({z, i, x, y});
				x += m.cell;
				maxx = std::max(maxx, x);
			}
			any = true;
		}
		f.rows = row + 1;
		f.w    = maxx + m.pad;
		f.h    = y + m.cell + m.pad;
		return f;
	}

	Flow flow_vertical(const int counts[zone_count], const Metrics& m, int max_height) {
		Flow f = flow(counts, m, max_height);
		for (auto& c : f.cells) {
			std::swap(c.x, c.y);
		}
		std::swap(f.w, f.h);
		return f;
	}
}    // namespace Bar_layout
