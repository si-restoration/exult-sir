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

#ifndef TOOLS_MODEL_H
#define TOOLS_MODEL_H

#include <string>
#include <vector>

class Game_object;

/*
 *  The model behind the Tools bar's TOOLS group. No SDL and no game state:
 *  it takes plain lists of what each party member carries, so a test can run
 *  it alone. The rows come from toolbar_items.txt (bundled per game, or the
 *  copy in the mod's patch folder). No shape number lives in C++.
 *
 *  toolbar_items.txt, one row per line, '#' starts a comment:
 *      tool    <id> <shape> [frame]     an instrument shown while carried (frame * or none: any)
 *      readout <id> <kind>              text beside the tool while carried: position, time or gold
 *      tool-extra <shape> [frame]       a shape the category table does not list (shown, no label)
 *      currency <shape>                 a shape the gold readout adds up (quantity of each)
 *      game <slot> ...                  shortcut-bar slots (gump_info.txt) shown in the GAME group
 *      party <slot> ...                 shortcut-bar slots shown in the PARTY group
 *      party-icon <tool id>             the PARTY group's inventory button uses that tool's art
 */

struct Tools_row {
	std::string id;
	int         shape   = 0;
	int         frame   = -1;    // -1: any frame
	std::string readout;         // "", "position", "time" or "gold"
	bool        extra   = false;
};

struct Tools_table {
	std::vector<Tools_row> rows;
	std::vector<int>       currency;
	std::vector<int>       game_slots;
	std::vector<int>       party_slots;
	std::string            party_icon;

	bool empty() const {
		return rows.empty() && game_slots.empty() && party_slots.empty();
	}
};

// What one object a party member carries looks like to the model.
struct Tools_item {
	int          shape = 0;
	int          frame = 0;
	int          count = 1;
	Game_object* obj   = nullptr;
};

struct Tools_carrier {
	std::string             name;
	std::vector<Tools_item> items;    // every object, nested ones included
};

struct Tools_slot {
	std::string  id;
	int          shape   = 0;
	int          frame   = 0;
	int          count   = 0;
	bool         carried = false;
	Game_object* first   = nullptr;
	std::string  carrier;    // names of the carriers, comma separated
	std::string  readout;    // kind from the table, "" for none
};

// Parse the text of one toolbar_items.txt. Malformed rows are ignored.
Tools_table parse_tools_table(const std::string& text);
// A patch table that has rows replaces the bundled one; otherwise the bundled one is used.
Tools_table choose_tools_table(const Tools_table& bundled, const Tools_table& patch);
// One slot per table row, in table order. A tool nobody carries is a slot with carried = false.
std::vector<Tools_slot> collect_tools(const std::vector<Tools_carrier>& party, const Tools_table& table);

#endif
