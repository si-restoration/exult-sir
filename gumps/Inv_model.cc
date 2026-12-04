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

#ifdef HAVE_CONFIG_H
#	include <config.h>
#endif

#include "Inv_model.h"

#include "Audio.h"
#include "actors.h"
#include "cheat.h"
#include "chunks.h"
#include "contain.h"
#include "flags.h"
#include "game.h"
#include "gamemap.h"
#include "gamewin.h"
#include "mouse.h"
#include "objiter.h"
#include "party.h"
#include "paths.h"
#include "ready.h"
#include "shapeid.h"
#include "shapeinf.h"
#include "ucmachine.h"

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <functional>

namespace {
	std::string lower(const std::string& s) {
		std::string out = s;
		std::transform(out.begin(), out.end(), out.begin(), [](unsigned char c) {
			return char(std::tolower(c));
		});
		return out;
	}

	// The refusal feedback of the classic drag and drop (drag.cc).
	void refuse(Inv_fail why) {
		Mouse* mouse = Mouse::mouse();
		if (mouse) {
			switch (why) {
			case Inv_fail::too_heavy:
				mouse->flash_shape(Mouse::tooheavy);
				break;
			case Inv_fail::out_of_range:
				mouse->flash_shape(Mouse::outofrange);
				break;
			case Inv_fail::no_room:
				mouse->flash_shape(Mouse::wontfit);
				break;
			default:
				mouse->flash_shape(Mouse::redx);
				break;
			}
		}
		if (why != Inv_fail::out_of_range && why != Inv_fail::no_room && Audio::get_ptr()) {
			Audio::get_ptr()->play_engine_sfx(
					Audio::game_sfx(76), nullptr, AUDIO_MAX_VOLUME, 0, static_cast<int>(Sfx_site::Drop_refused));
		}
	}

	Inv_result fail(Inv_fail why, bool feedback = true) {
		if (feedback) {
			refuse(why);
		}
		return Inv_result{false, why};
	}

	// Dragging_info's Check_weight: may `owner` (outermost) carry one more item?
	bool weight_ok(Game_object* item, Game_object* owner) {
		if (cheat.in_hack_mover() || !owner) {
			return true;
		}
		owner = owner->get_outermost();
		if (!owner->get_flag(Obj_flags::in_party)) {
			return true;
		}
		return (owner->get_weight() + item->get_weight()) / 10 <= owner->get_max_weight();
	}

	// The classic range rule for lifting something out of a member's inventory.
	bool reachable(Actor* member) {
		Actor* avatar = Game_window::get_instance()->get_main_actor();
		return cheat.in_hack_mover() || member == avatar || Fast_pathfinder_client::is_grabable(avatar, member);
	}

	void put_back(const Game_object_shared& keep, Container_game_object* from, int slot) {
		Game_object* obj = keep.get();
		Actor*       who = from->as_actor();
		if (slot >= 0 && who && who->add_readied(obj, slot, false, true, true)) {
			return;
		}
		// Like Dragging_info::put_back: try with the usecode, then without any check.
		if (!from->add(obj, false)) {
			from->add(obj, true);
		}
	}

	Game_object_shared make_copy(Game_object* obj, int quantity) {
		auto copy = Game_window::get_instance()->get_map()->create_ireg_object(obj->get_shapenum(), obj->get_framenum());
		copy->modify_quantity(quantity - 1);
		if (obj->get_flag(Obj_flags::okay_to_take)) {
			copy->set_flag(Obj_flags::okay_to_take);
		}
		if (obj->get_flag(Obj_flags::is_temporary)) {
			copy->set_flag(Obj_flags::is_temporary);
		}
		return copy;
	}
}    // namespace

const char* Inv_names::fail_name(Inv_fail f) {
	switch (f) {
	case Inv_fail::none:
		return "none";
	case Inv_fail::not_found:
		return "not_found";
	case Inv_fail::too_heavy:
		return "too_heavy";
	case Inv_fail::no_room:
		return "no_room";
	case Inv_fail::out_of_range:
		return "out_of_range";
	case Inv_fail::not_wearable:
		return "not_wearable";
	case Inv_fail::slot_busy:
		return "slot_busy";
	case Inv_fail::already_ready:
		return "already_ready";
	case Inv_fail::not_allowed:
		return "not_allowed";
	case Inv_fail::cannot_act:
		return "cannot_act";
	}
	return "?";
}

void Inv_model::collect_from(Actor* member, Container_game_object* cont, int depth) {
	Object_iterator next(cont->get_objects());
	Game_object*    obj;
	while ((obj = next.get_next()) != nullptr) {
		Inv_row row;
		row.obj                      = obj;
		row.member                   = member;
		row.parent                   = cont;
		row.depth                    = depth;
		row.slot                     = depth == 0 ? member->find_readied(obj) : -1;
		row.quantity                 = std::max(1, obj->get_quantity());
		row.weight                   = obj->get_weight();
		Container_game_object* inner = obj->as_container();
		row.is_bag                   = inner != nullptr && !obj->as_actor();
		row.tab                      = Inv_categories::categorise(obj);
		row.name                     = obj->get_name();
		// The engine puts the count in front of a stack's name ("30 arrows"); the
		// row keeps the count in `quantity`, so sorting and searching see the name.
		if (row.quantity > 1) {
			const auto digits = row.name.find_first_not_of("0123456789");
			if (digits != std::string::npos && digits > 0 && row.name[digits] == ' ') {
				row.name.erase(0, digits + 1);
			}
		}
		rows_.push_back(row);
		if (row.is_bag) {
			collect_from(member, inner, depth + 1);
		}
	}
}

void Inv_model::collect() {
	rows_.clear();
	members_.clear();
	for (int i = -1; i < Game_window::get_instance()->get_party_man()->get_count(); i++) {
		Actor* actor = Game_window::get_instance()->get_party_man()->get_actor(i);
		if (!actor) {
			continue;
		}
		Inv_member m;
		m.actor      = actor;
		m.npc        = actor->get_npc_num();
		m.weight     = actor->get_weight();
		m.max_weight = actor->get_max_weight();
		members_.push_back(m);
		collect_from(actor, actor, 0);
	}
}

const Inv_row* Inv_model::find(const Game_object* obj) const {
	for (const Inv_row& row : rows_) {
		if (row.obj == obj) {
			return &row;
		}
	}
	return nullptr;
}

std::vector<const Inv_row*> Inv_model::view(const Inv_filter& filter, Inv_sort sort, bool descending) const {
	std::vector<const Inv_row*> out;
	const std::string           needle = lower(filter.search);
	for (const Inv_row& row : rows_) {
		if (filter.member_npc >= 0 && row.member->get_npc_num() != filter.member_npc) {
			continue;
		}
		if (filter.tab != Inv_tab::all && row.tab != filter.tab) {
			continue;
		}
		if (filter.carried_only && row.depth != 0) {
			continue;
		}
		if (filter.bag) {
			bool inside = false;
			for (Game_object* up = row.obj->get_owner(); up; up = up->get_owner()) {
				if (up == filter.bag) {
					inside = true;
					break;
				}
			}
			if (!inside) {
				continue;
			}
		}
		if (!needle.empty() && lower(row.name).find(needle) == std::string::npos) {
			continue;
		}
		out.push_back(&row);
	}
	auto member_index = [this](const Inv_row* r) {
		for (size_t i = 0; i < members_.size(); i++) {
			if (members_[i].actor == r->member) {
				return int(i);
			}
		}
		return -1;
	};
	// The sort is stable and ends on the row order, so equal rows keep the
	// order they have in the real inventory.
	std::stable_sort(out.begin(), out.end(), [&](const Inv_row* a, const Inv_row* b) {
		int cmp = 0;
		switch (sort) {
		case Inv_sort::name:
			cmp = lower(a->name).compare(lower(b->name));
			break;
		case Inv_sort::weight:
			cmp = a->weight - b->weight;
			break;
		case Inv_sort::who:
			cmp = member_index(a) - member_index(b);
			break;
		case Inv_sort::quantity:
			cmp = a->quantity - b->quantity;
			break;
		}
		if (cmp == 0 && sort != Inv_sort::name) {
			cmp = lower(a->name).compare(lower(b->name));
		}
		return descending ? cmp > 0 : cmp < 0;
	});
	return out;
}

int Inv_model::count(const Inv_filter& filter, Inv_tab tab) const {
	Inv_filter f = filter;
	f.tab        = tab;
	return int(view(f, Inv_sort::name).size());
}

std::vector<Container_game_object*> Inv_model::bags_of(const Actor* member) const {
	std::vector<Container_game_object*> out;
	for (const Inv_row& row : rows_) {
		if (row.is_bag && row.member == member) {
			out.push_back(row.obj->as_container());
		}
	}
	return out;
}

const char* Inv_groups::key(Inv_group g) {
	return g == Inv_group::item ? "item" : g == Inv_group::container ? "container" : "companion";
}

Inv_group Inv_groups::from_key(const std::string& text) {
	return text == "item" ? Inv_group::item : text == "container" ? Inv_group::container : Inv_group::companion;
}

namespace {
	std::string hex_id(const void* p) {
		char buf[32];
		snprintf(buf, sizeof(buf), "b%llx", static_cast<unsigned long long>(reinterpret_cast<uintptr_t>(p)));
		return buf;
	}
}    // namespace

bool Inv_model::node_filter(const std::string& id, Inv_filter& out) const {
	out.member_npc   = -1;
	out.bag          = nullptr;
	out.tab          = Inv_tab::all;
	out.carried_only = false;
	if (id == "all") {
		return true;
	}
	if (id == "carried") {
		out.carried_only = true;
		return true;
	}
	if (id.size() > 1 && id[0] == 'm') {
		for (const Inv_member& m : members_) {
			if (id == "m" + std::to_string(m.npc)) {
				out.member_npc = m.npc;
				return true;
			}
		}
		return false;
	}
	if (id.size() > 1 && id[0] == 't') {
		Inv_tab tab;
		if (Inv_categories::from_key(id.substr(1), tab)) {
			out.tab = tab;
			return true;
		}
		return false;
	}
	if (id.size() > 1 && id[0] == 'b') {
		for (const Inv_row& row : rows_) {
			if (row.is_bag && hex_id(row.obj) == id) {
				out.bag = row.obj->as_container();
				return true;
			}
		}
	}
	return false;
}

std::string Inv_model::bag_node_id(const Game_object* bag) {
	return hex_id(bag);
}

std::string Inv_model::member_node_id(int npc) {
	return "m" + std::to_string(npc);
}

std::vector<Inv_node> Inv_model::tree(
		Inv_group group, const Inv_filter& base, const std::string& all_label, const std::string& carried_label) const {
	auto rows_of = [&](Inv_filter f) {
		f.search = base.search;
		return int(view(f, Inv_sort::name).size());
	};
	std::vector<Inv_node> out;
	Inv_node              all;
	all.id    = "all";
	all.label = all_label;
	all.count = rows_of(Inv_filter{});
	out.push_back(all);
	// The bags directly in `holder`, nested: node with its bags below it.
	std::function<void(const Container_game_object*, std::vector<Inv_node>&, bool)> bags_in
			= [&](const Container_game_object* holder, std::vector<Inv_node>& into, bool with_member) {
				  for (const Inv_row& row : rows_) {
					  if (!row.is_bag || row.parent != holder) {
						  continue;
					  }
					  Inv_node n;
					  n.id    = hex_id(row.obj);
					  n.label = row.name;
					  if (with_member && row.member) {
						  std::string who = row.member->get_npc_name();
						  n.label += " (" + (who.empty() ? row.member->get_name() : who) + ")";
					  }
					  Inv_filter f;
					  f.bag   = row.obj->as_container();
					  n.count = rows_of(f);
					  bags_in(row.obj->as_container(), n.children, false);
					  into.push_back(n);
				  }
			  };
	if (group == Inv_group::companion) {
		for (const Inv_member& m : members_) {
			Inv_node n;
			n.id            = member_node_id(m.npc);
			std::string who = m.actor->get_npc_name();
			n.label         = who.empty() ? m.actor->get_name() : who;
			Inv_filter f;
			f.member_npc = m.npc;
			n.count      = rows_of(f);
			bags_in(m.actor, n.children, false);
			out.push_back(n);
		}
	} else if (group == Inv_group::item) {
		for (int i = 1; i < Inv_categories::tab_count; i++) {
			Inv_node n;
			n.id    = std::string("t") + Inv_categories::key(Inv_tab(i));
			n.label = Inv_categories::label(Inv_tab(i));
			Inv_filter f;
			f.tab   = Inv_tab(i);
			n.count = rows_of(f);
			out.push_back(n);
		}
	} else {
		Inv_node n;
		n.id    = "carried";
		n.label = carried_label;
		Inv_filter f;
		f.carried_only = true;
		n.count        = rows_of(f);
		out.push_back(n);
		for (const Inv_member& m : members_) {
			bags_in(m.actor, out, true);
		}
	}
	return out;
}

/*
 *  Take `quantity` of a stack out of where it is, check the weight against
 *  `owner`, and hand the piece to `place`. Follows Dragging_info::drop: the
 *  whole stack is lifted first; on any failure it goes back where it was; if
 *  only part moved, the rest goes back too.
 */
namespace {
	template <class Place>
	Inv_result move_stack(const Inv_row& row, int quantity, Game_object* owner, bool theft_check, Place place) {
		Game_object*             obj          = row.obj;
		Container_game_object*   from         = row.parent;
		const int                slot         = row.slot;
		const bool               okay_to_move = obj->get_flag(Obj_flags::okay_to_take);
		const int                total        = obj->get_quantity();
		const Game_object_shared keep         = obj->shared_from_this();
		from->remove(obj);
		Game_object*       to_drop = obj;
		Game_object_shared copy;
		const bool         partial = quantity > 0 && quantity < total && obj->get_info().has_quantity();
		if (partial) {
			copy    = make_copy(obj, quantity);
			to_drop = copy.get();
		}
		if (!weight_ok(to_drop, owner)) {
			put_back(keep, from, slot);
			return fail(Inv_fail::too_heavy);
		}
		const Inv_fail why = place(to_drop);
		if (why != Inv_fail::none) {
			put_back(keep, from, slot);
			return fail(why);
		}
		Audio* audio = Audio::get_ptr();
		if (audio) {
			audio->play_engine_sfx(Audio::game_sfx(74), nullptr, AUDIO_MAX_VOLUME, 0, static_cast<int>(Sfx_site::Drop_gump));
		}
		if (partial) {
			obj->modify_quantity(-quantity);
			put_back(keep, from, slot);
		}
		Game_window* gwin = Game_window::get_instance();
		if (theft_check && !okay_to_move && !cheat.in_hack_mover() && !gwin->is_in_dungeon()) {
			gwin->theft();
		}
		return Inv_result{true, Inv_fail::none};
	}
}    // namespace

Inv_result Inv_model::ready(Game_object* obj, Actor* to) {
	const Inv_row* found = find(obj);
	if (!found) {
		return fail(Inv_fail::not_found, false);
	}
	const Inv_row row    = *found;
	Actor*        target = to ? to : row.member;
	if (std::none_of(members_.begin(), members_.end(), [target](const Inv_member& m) {
			return m.actor == target;
		})) {
		return fail(Inv_fail::not_allowed);
	}
	if (row.slot >= 0 && target == row.member) {
		return fail(Inv_fail::already_ready, false);
	}
	const Shape_info& inf = obj->get_info();
	if (inf.get_ready_type() == invalid_spot) {
		return fail(Inv_fail::not_wearable);
	}
	if (!reachable(row.member) || !reachable(target)) {
		return fail(Inv_fail::out_of_range);
	}
	// Only a real slot counts: Actor::add would otherwise tuck it in the belt or pack.
	int pref = 0;
	int alt1 = 0;
	int alt2 = 0;
	target->get_prefered_slots(obj, pref, alt1, alt2);
	const int best = target->find_best_spot(obj);
	if (best < 0 || (best != pref && best != alt1 && best != alt2)) {
		return fail(Inv_fail::slot_busy);
	}
	const std::weak_ptr<char> life = life_;
	// Readied usecode run by the move may close the screen that owns this model.
	const Inv_result res = move_stack(row, 0, target, false, [&](Game_object* to_drop) {
		if (!target->add(to_drop, false, false)) {
			return Inv_fail::slot_busy;
		}
		return Inv_fail::none;
	});
	if (!life.expired()) {
		collect();
	}
	return res;
}

Inv_result Inv_model::give(Game_object* obj, Actor* to, int quantity) {
	const Inv_row* found = find(obj);
	if (!found) {
		return fail(Inv_fail::not_found, false);
	}
	const Inv_row row = *found;
	if (!to || to == row.member || to == obj || std::none_of(members_.begin(), members_.end(), [to](const Inv_member& m) {
			return m.actor == to;
		})) {
		return fail(Inv_fail::not_allowed);
	}
	if (!reachable(row.member) || !reachable(to)) {
		return fail(Inv_fail::out_of_range);
	}
	const std::weak_ptr<char> life = life_;
	// Readied usecode run by the move may close the screen that owns this model.
	const Inv_result res = move_stack(row, quantity, to, true, [&](Game_object* to_drop) {
		return to->add(to_drop, false, true) ? Inv_fail::none : Inv_fail::no_room;
	});
	if (!life.expired()) {
		collect();
	}
	return res;
}

Inv_result Inv_model::put_in(Game_object* obj, Container_game_object* bag, int quantity) {
	const Inv_row* found = find(obj);
	if (!found) {
		return fail(Inv_fail::not_found, false);
	}
	const Inv_row  row     = *found;
	const Inv_row* bag_row = bag ? find(bag) : nullptr;
	// Only an ordinary bag of the party's own inventory, never the item itself,
	// the bag it is in already or a bag inside it.
	if (!bag_row || !bag_row->is_bag || bag == obj || bag == row.parent) {
		return fail(Inv_fail::not_allowed);
	}
	for (Game_object* up = bag->get_owner(); up; up = up->get_owner()) {
		if (up == obj) {
			return fail(Inv_fail::not_allowed);
		}
	}
	if (!reachable(row.member) || !reachable(bag_row->member)) {
		return fail(Inv_fail::out_of_range);
	}
	const std::weak_ptr<char> life = life_;
	// Readied usecode run by the move may close the screen that owns this model.
	const Inv_result res = move_stack(row, quantity, bag, true, [&](Game_object* to_drop) {
		return bag->add(to_drop, false, true) ? Inv_fail::none : Inv_fail::no_room;
	});
	if (!life.expired()) {
		collect();
	}
	return res;
}

Inv_result Inv_model::use(Game_object* obj) {
	const Inv_row* found = find(obj);
	if (!found) {
		return fail(Inv_fail::not_found, false);
	}
	Game_window* gwin = Game_window::get_instance();
	if (!gwin->main_actor_can_act()) {
		return fail(Inv_fail::cannot_act, false);
	}
	gwin->get_usecode()->init_conversation();
	const std::weak_ptr<char> life = life_;
	obj->activate(1);
	if (!life.expired()) {    // The usecode may have closed the screen.
		collect();
	}
	return Inv_result{true, Inv_fail::none};
}

Inv_result Inv_model::drop(Game_object* obj, int quantity) {
	const Inv_row* found = find(obj);
	if (!found) {
		return fail(Inv_fail::not_found, false);
	}
	const Inv_row row = *found;
	if (!reachable(row.member)) {
		return fail(Inv_fail::out_of_range);
	}
	// A free tile within two tiles of the member, like dropping on the map by them.
	const Tile_coord spot = Map_chunk::find_spot(row.member->get_tile(), 2, obj->get_shapenum(), obj->get_framenum(), 1);
	if (spot.tx == -1) {
		return fail(Inv_fail::no_room);
	}
	const std::weak_ptr<char> life = life_;
	// Readied usecode run by the move may close the screen that owns this model.
	const Inv_result res = move_stack(row, quantity, nullptr, false, [&](Game_object* to_drop) {
		to_drop->move(spot);
		return Inv_fail::none;
	});
	if (!life.expired()) {
		collect();
	}
	return res;
}
