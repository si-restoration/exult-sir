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
Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA  02110-1301, USA.
*/

#ifndef INV_CATEGORIES_H
#define INV_CATEGORIES_H

#include <string>
#include <vector>

class Game_object;

/*
 *  The tabs of the party inventory screen: what kind of thing an item is.
 *  `all` is the unfiltered view; every item has exactly one other tab.
 */
enum class Inv_tab : int {
	all = 0,
	weapons,
	armour,
	ammo,
	food,
	reagents,
	keys,
	valuables,
	tools,    // Things you use: lights, instruments, digging and farm tools, lockpicks.
	books,    // Shown as Documents: books, scrolls, maps, letters.
	quest,
	other,
	count_
};

// A subgroup of a tab ("swords" in weapons), from the `subgroups` section of item_categories.txt.
struct Inv_subgroup {
	std::string key;      // Lower case, unique over all tabs.
	std::string label;    // As the data file spells it.
};

namespace Inv_categories {
	constexpr int tab_count = static_cast<int>(Inv_tab::count_);

	// The name used for a tab in item_categories.txt ("weapons", "quest" ...).
	const char* key(Inv_tab tab);
	// The tab a data file name stands for; false if it is not one.
	bool from_key(const std::string& name, Inv_tab& tab);
	// The label shown on the tab (exultmsg), with an English fallback.
	const char* label(Inv_tab tab);

	/*
	 *  The tab of an item. Precedence: a row of item_categories.txt (the mod's
	 *  <PATCH> copy over the game's), then the engine's own data (ammo_info,
	 *  weapon_info, armor_info, the slot an item is worn in, other light
	 *  sources as tools, spellbooks), then other. A table row with the
	 *  category `none` removes a shipped row.
	 */
	Inv_tab categorise(int shape, int frame);
	Inv_tab categorise(Game_object* obj);

	// The tab a table row sets for this item; false if no row covers it.
	bool table_lookup(int shape, int frame, Inv_tab& tab);
	// The tab the engine's data alone gives (no table).
	Inv_tab from_engine_data(int shape, int frame);

	/*
	 *  Subgroups. item_categories.txt may define, per tab, an ordered list of
	 *  subgroups (`%%section subgroups`, rows `:tab/key/Label`) and place items
	 *  in them (`%%section subitems`, rows `:shape/frame/key`). The patch copy
	 *  replaces a shipped row for the same key, shape and frame; the label
	 *  `none` and the key `none` remove a shipped definition or row. A tab
	 *  with no definitions has no subgroups. Otherwise an item of the tab that
	 *  no row places is in the subgroup `other_subgroup`.
	 */
	extern const char* const  other_subgroup;
	std::vector<Inv_subgroup> subgroups(Inv_tab tab);
	/*
	 *  The subgroup key of an item of `tab`: "" when the tab has no subgroups.
	 *  A `subquality` row (:shape/quality/key) for the item's quality wins,
	 *  then a `subitems` row, then a `subspots` row (:spot/key, a ready spot
	 *  name such as head, torso, legs) for the shape's ready spot. A key that
	 *  is not a subgroup of the tab gives `other`. quality -1: not known.
	 */
	std::string subgroup_of(int shape, int frame, Inv_tab tab, int quality = -1);
	// Forget the tables; the next use reads them again.
	void reload();
	// Number of rows read from the shipped table and from the patch table.
	int shipped_rows();
	int patch_rows();
	/*
	 *  Test hook: read this file instead of <PATCH>/item_categories.txt
	 *  (an empty path reads no patch table). nullptr goes back to <PATCH>.
	 */
	void set_patch_override(const char* path);
}    // namespace Inv_categories

#endif
