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
#ifndef SHORTCUT_LAYOUT_H
#define SHORTCUT_LAYOUT_H
#include <string>
#include <vector>

/*
 *  The model of the customisable shortcut bar: which icons sit in which
 *  zone, in what order, where the bar is and how its cells flow into rows.
 *  No SDL and no game state, so make check can test it alone.
 *
 *  Four zones, left to right: Menu, Game functions, Gameplay and Quick slots.
 *  The first three hold icons the player picks, one choice per slot (the
 *  Options window shows a row for each slot). The fourth is the eight quick
 *  slots, on or off.
 */
namespace Bar_layout {
	enum Zone {
		zone_menu = 0,
		zone_game,
		zone_play,
		zone_quick,
		zone_count
	};

	constexpr int icon_zones = 3;

	// One icon the player can put in a zone. name_msg is its exultmsg id.
	struct Item {
		const char* id;
		int         zone;
		unsigned    name_msg;
	};

	const std::vector<Item>& catalogue();
	// How many slot rows a zone has, and the name of the zone in keys ("menu", "game", "play").
	int         slot_count(int zone);
	const char* zone_name(int zone);
	// The item ids of one zone, and the icon a slot has until the player chooses one ("empty" for no icon).
	std::vector<std::string> zone_choices(int zone);
	std::string              default_slot(int zone, int index);
	// Config key of a slot, e.g. config/shortcutbar/bg/menu_1 (index is 0-based, the key counts from 1).
	std::string slot_key(const std::string& game, int zone, int index);
	std::string game_key(const std::string& game, const char* name);
	// The icons of a zone from its slot values: "empty", unknown ids, ids of another zone and repeats are dropped.
	std::vector<std::string> resolve_zone(int zone, const std::vector<std::string>& slot_values);

	struct Point {
		int x = 0;
		int y = 0;

		bool operator==(const Point& o) const {
			return x == o.x && y == o.y;
		}
	};

	struct Area {
		int x = 0;    // the game area on screen
		int y = 0;
		int w = 0;
		int h = 0;
	};

	// Keep a bar of w by h fully inside the area.
	Point clamp_pos(Point p, int w, int h, const Area& a);
	// Where the bar starts: top centre a little below the edge, and flush against the top edge (Dock to top).
	Point default_pos(int w, const Area& a);
	Point dock_pos(int w, const Area& a);
	// "x,y" in game pixels relative to the area; false when it is not a pair.
	std::string format_pos(Point p);
	bool        parse_pos(const std::string& text, Point& out);
	std::string pos_key(const std::string& game, const Area& a);
	// Where the bar is: own (the player's position, from the config), dock or default.
	enum class Place {
		own,
		dock,
		reset
	};
	Place place_from(const std::string& value);

	// Flow the cells into rows. counts is the number of cells in each zone; a zone is kept on one row when
	// it fits on a fresh one. Positions are relative to the bar's top left corner.
	struct Cell {
		int zone  = 0;
		int index = 0;
		int x     = 0;
		int y     = 0;
	};

	struct Flow {
		std::vector<Cell> cells;
		int               w    = 0;
		int               h    = 0;
		int               grip = 0;    // width of the grip at the left of the first row (the top of the first column when vertical)
		int               rows = 0;    // rows when horizontal, columns when vertical
	};

	struct Metrics {
		int cell     = 22;    // one icon's square
		int pad      = 3;     // around the whole bar
		int zone_gap = 8;     // between zones (a divider is drawn in it)
		int grip     = 7;
	};

	Flow flow(const int counts[zone_count], const Metrics& m, int max_width);
	// The same flow turned on its side, for a bar docked to the left or right edge: zones stack top to bottom,
	// the grip is at the top, and a zone that does not fit max_height starts a new column. Cell positions and
	// the size are the transpose of flow(counts, m, max_height).
	Flow flow_vertical(const int counts[zone_count], const Metrics& m, int max_height);
}    // namespace Bar_layout
#endif
