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
/*
 *  Unit test for Bar_layout (run by make check): slot resolution, clamping,
 *  positions and the row flow. No game is needed.
 */
#ifdef HAVE_CONFIG_H
#	include <config.h>
#endif
#include "Shortcut_layout.h"

#include <cstdio>
using namespace Bar_layout;
static int failures = 0;
#define CHECK(cond)                                                    \
	do {                                                               \
		if (!(cond)) {                                                 \
			std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #cond); \
			++failures;                                                \
		}                                                              \
	} while (0)

int main() {
	// Zones and defaults.
	CHECK(slot_count(zone_menu) == 3 && slot_count(zone_game) == 6 && slot_count(zone_play) == 6 && slot_count(zone_quick) == 0);
	CHECK(zone_choices(zone_menu).size() == 3);
	CHECK(default_slot(zone_game, 0) == "map" && default_slot(zone_game, 4) == "empty" && default_slot(zone_play, 9) == "empty");
	CHECK(slot_key("bg", zone_play, 1) == "config/shortcutbar/bg/play_2");
	// The defaults of every zone resolve to icons of that zone, in the zone's order.
	for (int z = 0; z < icon_zones; ++z) {
		std::vector<std::string> v;
		for (int i = 0; i < slot_count(z); ++i) {
			v.push_back(default_slot(z, i));
		}
		const auto r = resolve_zone(z, v);
		CHECK(!r.empty());
		CHECK(r[0] == default_slot(z, 0));
	}
	// Choosing and ordering: none, repeats, strangers and other zones' icons are dropped.
	{
		const auto r = resolve_zone(zone_game, {"combat", "empty", "map", "combat", "watch", "bogus", "journal"});
		CHECK(r.size() == 3 && r[0] == "combat" && r[1] == "map" && r[2] == "journal");
		CHECK(resolve_zone(zone_menu, {"empty", "empty"}).empty());
	}
	// Clamping keeps the whole bar on the area.
	{
		const Area a{0, 0, 320, 200};
		CHECK(clamp_pos({-5, -9}, 100, 28, a) == Point({0, 0}));
		CHECK(clamp_pos({300, 190}, 100, 28, a) == Point({220, 172}));
		CHECK(clamp_pos({50, 60}, 100, 28, a) == Point({50, 60}));
		// A bar wider than the area sits at 0.
		CHECK(clamp_pos({40, 0}, 400, 28, a) == Point({0, 0}));
	}
	// Dock and default positions.
	{
		const Area a{0, 0, 320, 200};
		CHECK(dock_pos(100, a) == Point({110, 0}));
		CHECK(default_pos(100, a) == Point({110, 6}));
		CHECK(place_from("dock") == Place::dock && place_from("reset") == Place::reset && place_from("") == Place::own
			  && place_from("x") == Place::own);
	}
	// Position text.
	{
		Point p;
		CHECK(parse_pos("12,34", p) && p == Point({12, 34}));
		CHECK(parse_pos("-3,4", p) && p == Point({-3, 4}));
		CHECK(!parse_pos("", p) && !parse_pos("12", p) && !parse_pos("1,2,3", p) && !parse_pos("a,b", p));
		CHECK(format_pos({7, 8}) == "7,8");
		CHECK(pos_key("si", Area{0, 0, 640, 400}) == "config/shortcutbar/si/pos_640x400");
	}
	// Flow: one row when it fits, wrapping by zone when it does not, every cell inside the width.
	{
		Metrics    m;
		const int  counts[zone_count] = {3, 4, 5, 8};
		const Flow wide               = flow(counts, m, 1000);
		CHECK(wide.rows == 1 && wide.cells.size() == 20);
		CHECK(wide.h == m.pad * 2 + m.cell);
		const Flow narrow = flow(counts, m, 320);
		CHECK(narrow.rows >= 2 && narrow.cells.size() == 20);
		for (const auto& c : narrow.cells) {
			CHECK(c.x >= 0 && c.x + m.cell <= narrow.w && c.y + m.cell <= narrow.h);
		}
		CHECK(narrow.w <= 320);
		// No two cells overlap.
		for (size_t i = 0; i < narrow.cells.size(); ++i) {
			for (size_t j = i + 1; j < narrow.cells.size(); ++j) {
				const Cell& a = narrow.cells[i];
				const Cell& b = narrow.cells[j];
				CHECK(!(a.x < b.x + m.cell && b.x < a.x + m.cell && a.y < b.y + m.cell && b.y < a.y + m.cell));
			}
		}
		// A zone that fits a row stays whole on it.
		const int  quick_only[zone_count] = {0, 0, 0, 8};
		const Flow q                      = flow(quick_only, m, 1000);
		CHECK(q.rows == 1 && q.cells.size() == 8);
		const int none[zone_count] = {0, 0, 0, 0};
		CHECK(flow(none, m, 320).cells.empty());
		// A tiny width still places every cell.
		CHECK(flow(counts, m, 10).cells.size() == 20);
	}
	// Vertical flow (a bar docked left or right): the transpose, zones stacked in order, quick slots after them.
	{
		Metrics    m;
		const int  counts[zone_count] = {3, 4, 5, 0};
		const Flow h                  = flow(counts, m, 1000);
		const Flow v                  = flow_vertical(counts, m, 1000);
		CHECK(v.cells.size() == 12 && v.w == h.h && v.h == h.w && v.rows == 1);
		for (size_t i = 0; i < v.cells.size(); ++i) {
			CHECK(v.cells[i].x == h.cells[i].y && v.cells[i].y == h.cells[i].x);
			CHECK(v.cells[i].zone == h.cells[i].zone && v.cells[i].index == h.cells[i].index);
		}
		// Zones keep their order from the top down.
		for (size_t i = 1; i < v.cells.size(); ++i) {
			CHECK(v.cells[i].y > v.cells[i - 1].y);
		}
		// The grip's room is at the top of the first column.
		CHECK(v.cells[0].y == m.pad + m.grip);
		// With the quick slots, a short area gives a second column and every cell stays inside it.
		const int  all[zone_count] = {3, 4, 5, 8};
		const Flow tall            = flow_vertical(all, m, 200);
		CHECK(tall.rows >= 2 && tall.cells.size() == 20 && tall.h <= 200);
		for (const auto& c : tall.cells) {
			CHECK(c.x >= 0 && c.x + m.cell <= tall.w && c.y >= 0 && c.y + m.cell <= tall.h);
		}
		const int none[zone_count] = {0, 0, 0, 0};
		CHECK(flow_vertical(none, m, 200).cells.empty());
	}
	if (failures == 0) {
		std::printf("shortcut_layout_test: PASS\n");
	}
	return failures == 0 ? 0 : 1;
}
