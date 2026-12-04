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

#ifndef INV_MODEL_H
#define INV_MODEL_H

#include "Inv_categories.h"

#include <memory>
#include <string>
#include <vector>

class Actor;
class Container_game_object;
class Game_object;

/*
 *  One item of the party inventory. It refers to the real object: there is
 *  no parallel copy of the inventory. A row is only good until the next
 *  collect() (an action may delete or combine the object), so rebuild the
 *  model after every action.
 */
struct Inv_row {
	Game_object*           obj      = nullptr;
	Actor*                 member   = nullptr;    // Whose inventory it is in.
	Container_game_object* parent   = nullptr;    // What holds it: the member or a bag.
	int                    depth    = 0;          // 0 when carried by the member itself.
	int                    slot     = -1;         // Readied spot index, or -1.
	int                    quantity = 1;
	int                    weight   = 0;    // Of the whole stack, in the engine's units (tenths of a stone).
	bool                   is_bag   = false;
	Inv_tab                tab      = Inv_tab::other;
	std::string            name;
};

enum class Inv_sort {
	name,
	weight,
	who,
	quantity
};

// What the screen shows: any of these narrows the list.
struct Inv_filter {
	int                    member_npc = -1;         // NPC number, -1 for the whole party.
	Container_game_object* bag        = nullptr;    // Only this bag and the bags in it.
	Inv_tab                tab        = Inv_tab::all;
	std::string            search;                  // Case-insensitive part of the name.
	bool                   carried_only = false;    // Only what a member holds itself, not what is in a bag.
};

// How the sidebar tree groups the items.
enum class Inv_group {
	companion,
	item,
	container
};

// One node of the sidebar tree. The id says what selecting it shows
// (see Inv_model::node_filter); counts are the rows it shows.
struct Inv_node {
	std::string           id;
	std::string           label;
	int                   count = 0;
	std::vector<Inv_node> children;
};

namespace Inv_groups {
	const char* key(Inv_group g);
	// "companion", "item" or "container"; anything else gives Companion.
	Inv_group from_key(const std::string& text);
}    // namespace Inv_groups

enum class Inv_fail {
	none,
	not_found,        // The object is not in a party inventory any more.
	too_heavy,        // The new owner could not carry it (the classic weight rule).
	no_room,          // The bag or the ground has no space for it.
	out_of_range,     // The member is out of the Avatar's reach (classic rule).
	not_wearable,     // Ready: the item has no slot.
	slot_busy,        // Ready: its slot is taken, or two-handed rules forbid it.
	already_ready,    // Ready: it is readied already.
	not_allowed,      // The item may not go there (into itself, a non-container ...).
	cannot_act        // Use: the Avatar cannot act now.
};

struct Inv_result {
	bool     ok     = false;
	Inv_fail reason = Inv_fail::none;
};

// One party member, for the party strip: carried weight against the limit.
struct Inv_member {
	Actor* actor      = nullptr;
	int    npc        = -1;
	int    weight     = 0;    // Engine units (tenths of a stone).
	int    max_weight = 0;    // Stones.
};

class Inv_model {
	std::vector<Inv_row>    rows_;
	std::vector<Inv_member> members_;
	// Expires when the model is destroyed. Game code that an action runs
	// (usecode, a gump the engine opens) may close the screen that owns it.
	std::shared_ptr<char> life_ = std::make_shared<char>();

	void collect_from(Actor* member, Container_game_object* cont, int depth);

public:
	Inv_model()                            = default;
	Inv_model(const Inv_model&)            = delete;
	Inv_model& operator=(const Inv_model&) = delete;

	// Watch this to know whether the model (and the screen that owns it)
	// still exists after running game code.
	std::weak_ptr<char> life() const {
		return life_;
	}

	// Rebuild the rows and the member list from the party now.
	void collect();

	const std::vector<Inv_row>& rows() const {
		return rows_;
	}

	const std::vector<Inv_member>& members() const {
		return members_;
	}

	// The row of an object, or nullptr.
	const Inv_row* find(const Game_object* obj) const;
	// Rows passing the filter, ordered. Bags in the party's real inventory are never reordered.
	std::vector<const Inv_row*> view(const Inv_filter& filter, Inv_sort sort, bool descending = false) const;
	// How many rows pass the filter with its tab replaced by `tab`.
	int count(const Inv_filter& filter, Inv_tab tab) const;
	// The bags of a member (all depths), for the Where filter.
	std::vector<Container_game_object*> bags_of(const Actor* member) const;

	/*
	 *  The sidebar tree. The first node is "all" (everything). Under it every
	 *  row belongs to exactly one top-level node: Companion = a node per member
	 *  (its bags nested as they are), Item = a node per category, Container =
	 *  "carried" (what the members hold themselves) and a node per bag a member
	 *  holds, bags inside bags nested. `base` (the search text) narrows the
	 *  counts. `all_label` and `carried_label` name the two nodes that are not
	 *  members, bags or categories.
	 */
	std::vector<Inv_node> tree(
			Inv_group group, const Inv_filter& base, const std::string& all_label, const std::string& carried_label) const;
	// What selecting a node shows: sets member_npc, bag, tab and carried_only of `out`
	// (and leaves its search alone). False if the id is not in the model.
	bool node_filter(const std::string& id, Inv_filter& out) const;
	// The node ids of a bag and of a member.
	static std::string bag_node_id(const Game_object* bag);
	static std::string member_node_id(int npc);

	/*
	 *  Actions. Each goes through the same engine paths as dragging, with the
	 *  same checks and the same refusal feedback (red cross or heavy pointer
	 *  and the refusal sound), and leaves the item where it was on failure.
	 *  Give, put_in and drop move `quantity` of a stack (0: the whole stack).
	 *  Every action rebuilds the model before it returns.
	 */
	// Put the item in the slot it is worn in (the member who has it, or `to`).
	Inv_result ready(Game_object* obj, Actor* to = nullptr);
	// Hand the item to another party member (the engine's Actor::add).
	Inv_result give(Game_object* obj, Actor* to, int quantity = 0);
	// Put the item into a bag or other container.
	Inv_result put_in(Game_object* obj, Container_game_object* bag, int quantity = 0);
	// Double-click: the item's usecode.
	Inv_result use(Game_object* obj);
	// Put it on the ground by the member who has it.
	Inv_result drop(Game_object* obj, int quantity = 0);
};

namespace Inv_names {
	const char* fail_name(Inv_fail f);
}

#endif
