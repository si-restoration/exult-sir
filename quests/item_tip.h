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
#ifndef ITEM_TIP_H
#define ITEM_TIP_H
#include <string>
#include <vector>

/*
 *  What a rich item tooltip says (docs/rich_tooltips.md). A pure function from facts about an item to lines of text,
 *  so the wording and the order are tested without a game. The window code (gumps/Mui_item_tip) gathers the facts
 *  and paints the lines. No game or window types.
 */
struct Item_tip_facts {
	std::string name;                  // The item's name; a tip with no name has no lines.
	int         weight_tenths = -1;    // Tenths of a stone, -1 = not shown.
	int         damage        = -1;    // Weapon damage, -1 = not a weapon.
	int         armour        = -1;    // Armour protection, -1 = not armour.
	std::string lore;                  // The codex's line, empty = none.
};

// Words for the stat lines. "%1" is replaced by the number ("1.5" for a weight).
struct Item_tip_words {
	std::string weight = "Weight %1";
	std::string damage = "Damage %1";
	std::string armour = "Armour %1";
};

// Line 0 is the name, then weight, damage, armour in that order (each only when given), then the lore line.
std::vector<std::string> item_tip_lines(const Item_tip_facts& facts, const Item_tip_words& words);
// "1.5" for 15 tenths.
std::string item_tip_weight_text(int tenths);
#endif
