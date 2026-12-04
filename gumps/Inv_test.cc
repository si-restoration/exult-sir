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

#include "Inv_test.h"

#include "Configuration.h"
#include "Container_list_gump.h"
#include "Gump.h"
#include "Gump_manager.h"
#include "Gump_skin.h"
#include "Inv_categories.h"
#include "Inv_model.h"
#include "Inventory_gump.h"
#include "Mui_paperdoll.h"
#include "Mui_selftest.h"
#include "Mui_widgets.h"
#include "Pad_logic.h"
#include "ShortcutBar_gump.h"
#include "Valuables_purse.h"
#include "actors.h"
#include "chunks.h"
#include "contain.h"
#include "exult.h"
#include "files/utils.h"
#include "flags.h"
#include "fnames.h"
#include "game.h"
#include "gamemap.h"
#include "gamewin.h"
#include "gumpinf.h"
#include "imagewin.h"
#include "misc_buttons.h"
#include "mouse.h"
#include "party.h"
#include "shapeid.h"
#include "shapeinf.h"
#include "shapevga.h"
#include "tqueue.h"
#include "ucinternal.h"
#include "ucmachine.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <vector>

// The one door into Usecode_internal's party functions (a friend of it).
class Inv_test_usecode {
public:
	static Usecode_internal* machine() {
		return static_cast<Usecode_internal*>(Game_window::get_instance()->get_usecode());
	}

	static Usecode_value count(Usecode_value& o, Usecode_value& s, Usecode_value& q, Usecode_value& f) {
		return machine()->count_objects(o, s, q, f);
	}

	static Usecode_value remove(Usecode_value& n, Usecode_value& s, Usecode_value& q, Usecode_value& f) {
		return machine()->remove_party_items(n, s, q, f);
	}

	static Usecode_value add(Usecode_value& n, Usecode_value& s, Usecode_value& q, Usecode_value& f, Usecode_value& t) {
		return machine()->add_party_items(n, s, q, f, t);
	}
};

namespace {
	Inv_model model;

	// Objects the script made, by name.
	std::map<std::string, Game_object_shared> labels;
	Inv_result                                last_result;

	void report(bool ok, const std::string& what, const std::string& got) {
		Mui_selftest::report(ok, what, got);
	}

	bool tab_from_text(const std::string& text, Inv_tab& tab) {
		return Inv_categories::from_key(text, tab);
	}

	Game_object* labelled(const std::string& name) {
		const auto it = labels.find(name);
		return it == labels.end() ? nullptr : it->second.get();
	}

	// "npc:N" -> the party member with that NPC number.
	Actor* member_of(const std::string& spec) {
		if (spec.compare(0, 4, "npc:") != 0) {
			return nullptr;
		}
		return Game_window::get_instance()->get_npc(std::atol(spec.c_str() + 4));
	}

	Container_game_object* bag_of(const std::string& spec) {
		if (spec.compare(0, 4, "bag:") != 0) {
			return nullptr;
		}
		Game_object* obj = labelled(spec.substr(4));
		return obj ? obj->as_container() : nullptr;
	}

	// Every item shape: what the engine data says it is, and whether the tab agrees.
	void check_all_classes() {
		Shape_manager* shapes  = Shape_manager::get_instance();
		const int      count   = shapes->get_shapes().get_num_shapes();
		int            checked = 0;
		int            dual    = 0;
		int            failed  = 0;
		std::string    first_failures;
		for (int shape = 0; shape < count; shape++) {
			const Shape_info&    inf = ShapeID::get_info(shape);
			std::vector<Inv_tab> classes;
			if (inf.has_ammo_info()) {
				classes.push_back(Inv_tab::ammo);
			}
			if (inf.has_weapon_info()) {
				classes.push_back(Inv_tab::weapons);
			}
			if (inf.has_armor_info()) {
				classes.push_back(Inv_tab::armour);
			}
			// Things you use (a torch, a shovel) may have weapon data and still be tools.
			Inv_tab listed = Inv_tab::other;
			if (!classes.empty()
				&& (inf.has_light_info() || (Inv_categories::table_lookup(shape, -1, listed) && listed == Inv_tab::tools))) {
				classes.push_back(Inv_tab::tools);
			}
			if (classes.empty()) {
				continue;
			}
			checked++;
			if (classes.size() > 1) {
				dual++;
			}
			const int frames = std::max(1, ShapeID(shape, 0).get_num_frames());
			for (int frame = 0; frame < frames; frame++) {
				const Inv_tab got = Inv_categories::categorise(shape, frame);
				bool          ok  = false;
				for (const Inv_tab t : classes) {
					ok = ok || t == got;
				}
				if (!ok) {
					failed++;
					if (failed <= 10) {
						first_failures
								+= " " + std::to_string(shape) + "/" + std::to_string(frame) + "=" + Inv_categories::key(got);
					}
				}
			}
		}
		std::cout << "MUI-TEST info classes checked " << checked << " shapes, " << dual << " with more than one class" << std::endl;
		report(failed == 0 && checked > 0, "every weapon, armour and ammo shape in its tab",
			   std::to_string(failed) + " wrong" + first_failures);
	}

	// A tab-separated list of every shape and frame with its name and tab, for
	// writing item_categories.txt rows.
	void list_items(const std::string& path) {
		std::ofstream out(path);
		if (!out) {
			report(false, "inv-list " + path, "cannot write");
			return;
		}
		Shape_manager* shapes = Shape_manager::get_instance();
		const int      count  = shapes->get_shapes().get_num_shapes();
		Game_map*      map    = Game_window::get_instance()->get_map();
		for (int shape = 0; shape < count; shape++) {
			const int frames = std::max(1, ShapeID(shape, 0).get_num_frames());
			for (int frame = 0; frame < frames; frame++) {
				std::string name = "?";
				if (auto obj = map->create_ireg_object(shape, frame)) {
					name = obj->get_name();
				}
				Inv_tab    shipped  = Inv_tab::other;
				const bool in_table = Inv_categories::table_lookup(shape, frame, shipped);
				out << shape << '\t' << frame << '\t' << name << '\t' << ShapeID::get_info(shape).get_weight() << '\t'
					<< Inv_categories::key(Inv_categories::categorise(shape, frame)) << '\t' << (in_table ? "table" : "engine")
					<< '\t' << int(ShapeID::get_info(shape).get_ready_type()) << '\t'
					<< int(ShapeID::get_info(shape).get_shape_class()) << '\t'
					<< Inv_categories::subgroup_of(shape, frame, Inv_categories::categorise(shape, frame)) << '\n';
			}
		}
		std::cout << "MUI-TEST info inv-list wrote " << path << std::endl;
	}

	// inv-new LABEL SHAPE FRAME QTY npc:N|bag:LABEL|world
	void make_item(std::istringstream& args) {
		std::string label;
		std::string where;
		int         shape = 0;
		int         frame = 0;
		int         qty   = 1;
		args >> label >> shape >> frame >> qty >> where;
		Game_map* map = Game_window::get_instance()->get_map();
		auto      obj = map->create_ireg_object(shape, frame);
		if (!obj) {
			report(false, "inv-new " + label, "no such shape");
			return;
		}
		if (qty > 1 && obj->get_info().has_quantity()) {
			obj->modify_quantity(qty - 1);
		}
		obj->set_flag(Obj_flags::okay_to_take);
		bool added = false;
		if (Actor* actor = member_of(where)) {
			added = actor->add(obj.get(), true, false);
		} else if (Container_game_object* bag = bag_of(where)) {
			added = bag->add(obj.get(), true, false);
		} else if (where == "world" || where.compare(0, 6, "world:") == 0) {
			// On the ground two tiles east of the Avatar (a cupboard, a chest), or at world:DX,DY from them.
			int dx = 2;
			int dy = 0;
			if (where.size() > 6) {
				std::sscanf(where.c_str() + 6, "%d,%d", &dx, &dy);
			}
			if (Actor* avatar = Game_window::get_instance()->get_main_actor()) {
				const Tile_coord t = avatar->get_tile();
				obj->move(t.tx + dx, t.ty + dy, t.tz);
				added = obj->get_cx() != 255;
			}
		}
		labels[label] = obj;
		report(added, "inv-new " + label + " in " + where, added ? "added" : "not added");
		model.collect();
	}

	// Where an object is, as the text the scripts compare with.
	std::string where_is(Game_object* obj) {
		if (!obj) {
			return "unknown";
		}
		Container_game_object* owner = obj->get_owner();
		if (!owner) {
			return obj->get_cx() == 255 ? "gone" : "ground";
		}
		if (Actor* actor = owner->as_actor()) {
			const int slot = actor->find_readied(obj);
			return "npc:" + std::to_string(actor->get_npc_num()) + (slot >= 0 ? " slot:" + std::to_string(slot) : " loose");
		}
		for (const auto& [name, held] : labels) {
			if (held.get() == owner) {
				return "bag:" + name;
			}
		}
		return "bag:?";
	}

	bool do_action(const std::string& rest) {
		std::istringstream args(rest);
		std::string        action;
		std::string        label;
		std::string        target;
		int                qty = 0;
		args >> action >> label >> target >> qty;
		Game_object* obj = labelled(label);
		model.collect();
		if (action == "ready") {
			last_result = model.ready(obj, member_of(target));
		} else if (action == "give") {
			last_result = model.give(obj, member_of(target), qty);
		} else if (action == "put") {
			last_result = model.put_in(obj, bag_of(target), qty);
		} else if (action == "use") {
			last_result = model.use(obj);
		} else if (action == "drop") {
			// The quantity may stand in the target's place.
			if (!target.empty() && std::isdigit(static_cast<unsigned char>(target[0]))) {
				qty = std::atoi(target.c_str());
			}
			last_result = model.drop(obj, qty);
		} else {
			return false;
		}
		std::cout << "MUI-TEST info inv-do " << rest << " -> " << (last_result.ok ? "ok" : "fail") << ' '
				  << Inv_names::fail_name(last_result.reason) << std::endl;
		return true;
	}

	// inv-expect-count TAB N [npc:N] [bag:LABEL] [search TEXT]
	void expect_count(const std::string& rest) {
		std::istringstream args(rest);
		std::string        tab_text;
		int                want = 0;
		args >> tab_text >> want;
		Inv_tab tab = Inv_tab::all;
		if (!tab_from_text(tab_text, tab)) {
			report(false, "inv-expect-count " + rest, "unknown tab");
			return;
		}
		Inv_filter  filter;
		std::string word;
		while (args >> word) {
			if (Actor* actor = member_of(word)) {
				filter.member_npc = actor->get_npc_num();
			} else if (Container_game_object* bag = bag_of(word)) {
				filter.bag = bag;
			} else if (word == "search") {
				std::getline(args, filter.search);
				const auto b  = filter.search.find_first_not_of(' ');
				filter.search = b == std::string::npos ? std::string() : filter.search.substr(b);
			}
		}
		model.collect();
		const int got = model.count(filter, tab);
		report(got == want, "inv count " + rest, std::to_string(got));
	}

	// inv-expect-first SORT [desc] LABEL [npc:N|bag:LABEL]: first row of the sorted view.
	void expect_first(const std::string& rest) {
		std::istringstream args(rest);
		std::string        sort_text;
		std::string        word;
		std::string        label;
		bool               desc = false;
		Inv_filter         filter;
		args >> sort_text;
		while (args >> word) {
			if (word == "desc") {
				desc = true;
			} else if (Actor* actor = member_of(word)) {
				filter.member_npc = actor->get_npc_num();
			} else if (Container_game_object* bag = bag_of(word)) {
				filter.bag = bag;
			} else {
				label = word;
			}
		}
		Inv_sort sort = Inv_sort::name;
		if (sort_text == "weight") {
			sort = Inv_sort::weight;
		} else if (sort_text == "who") {
			sort = Inv_sort::who;
		} else if (sort_text == "quantity") {
			sort = Inv_sort::quantity;
		}
		model.collect();
		const auto view = model.view(filter, sort, desc);
		const bool ok   = !view.empty() && view.front()->obj == labelled(label);
		report(ok, "inv first of " + rest, view.empty() ? "<empty>" : view.front()->name);
	}

	// ---- The screen itself (inv-gump ...) ----

	int last_width = 0;
	int noted_x    = 0;
	int noted_y    = 0;

	bool inv_tab_from(const std::string& text, Inv_tab& tab) {
		return Inv_categories::from_key(text, tab);
	}

	Actor* member_by_npc(long npc) {
		return Game_window::get_instance()->get_npc(npc);
	}

	// The doll size multiples noted by "inv-pd doll-scale".
	std::vector<std::array<int, 3>>& doll_scales() {
		static std::vector<std::array<int, 3>> scales;
		return scales;
	}

	// The doll's size and anchor "inv-pd note-doll" noted for each character (npc number to k, x, y).
	std::map<std::string, std::array<int, 3>>& doll_notes() {
		static std::map<std::string, std::array<int, 3>> notes;
		return notes;
	}

	// The classic gump a "npc:N" or "bag:LABEL" spec is shown in, or nullptr.
	Gump* classic_gump(const std::string& spec) {
		Gump_manager* gm = Game_window::get_instance()->get_gump_man();
		if (Actor* actor = member_of(spec)) {
			return gm->find_gump(actor, c_any_shapenum);
		}
		if (Container_game_object* bag = bag_of(spec)) {
			return gm->find_gump(bag, c_any_shapenum);
		}
		return nullptr;
	}

	// A drag in window coordinates: press, a few moves, release.
	bool drag_between(const Gump* from, int fx, int fy, const Gump* to, int tx, int ty) {
		float fwx;
		float fwy;
		float twx;
		float twy;
		if (!Mui_selftest::game_to_window(from, fx, fy, fwx, fwy) || !Mui_selftest::game_to_window(to, tx, ty, twx, twy)) {
			return false;
		}
		Mui_selftest::mouse_event(fwx, fwy, 0, 0);
		Mui_selftest::mouse_event(fwx, fwy, 1, 1);
		for (int step = 1; step <= 4; step++) {
			const float t = float(step) / 4.0f;
			Mui_selftest::mouse_event(fwx + (twx - fwx) * t, fwy + (twy - fwy) * t, 0, 1);
		}
		Mui_selftest::mouse_event(twx, twy, 2, 1);
		return true;
	}

	bool checkmark_centre(const Gump* g, int& gx, int& gy) {
		for (auto* elem : g->get_elems()) {
			if (auto* check = dynamic_cast<Checkmark_button*>(elem)) {
				// The middle of the tick may be transparent: the pixel nearest the middle whose
				// neighbours within two pixels are all on the tick, so a click mapped through a
				// scaled layer and back (a pixel or two off) still lands on it.
				const TileRect r      = check->get_rect();
				int            best   = -1;
				auto           on_all = [check](int cx, int cy) {
                    for (int ny = cy - 2; ny <= cy + 2; ny++) {
                        for (int nx = cx - 2; nx <= cx + 2; nx++) {
                            if (!check->on_button(nx, ny)) {
                                return false;
                            }
                        }
                    }
                    return true;
				};
				for (int py = r.y; py < r.y + r.h; py++) {
					for (int px = r.x; px < r.x + r.w; px++) {
						const int d = std::abs(px - (r.x + r.w / 2)) + std::abs(py - (r.y + r.h / 2));
						if (on_all(px, py) && (best < 0 || d < best)) {
							best = d;
							gx   = px;
							gy   = py;
						}
					}
				}
				return best >= 0;
			}
		}
		return false;
	}

	bool click_game(const Gump* g, int gx, int gy) {
		float wx;
		float wy;
		if (!Mui_selftest::game_to_window(g, gx, gy, wx, wy)) {
			return false;
		}
		Mui_selftest::click_window(wx, wy, 1);
		return true;
	}

	Inventory_gump::Action action_from(const std::string& name, bool& ok) {
		ok = true;
		if (name == "ready") {
			return Inventory_gump::Action::ready;
		}
		if (name == "give") {
			return Inventory_gump::Action::give;
		}
		if (name == "put") {
			return Inventory_gump::Action::put_in;
		}
		if (name == "use") {
			return Inventory_gump::Action::use;
		}
		if (name == "drop") {
			return Inventory_gump::Action::drop;
		}
		if (name == "show") {
			return Inventory_gump::Action::show;
		}
		ok = false;
		return Inventory_gump::Action::use;
	}

	// A tree node of the party inventory from a script: all | carried | npc:N | bag:LABEL | item:KEY.
	bool node_of(const std::string& spec, std::string& id) {
		if (spec == "all" || spec == "carried") {
			id = spec;
			return true;
		}
		if (spec.compare(0, 4, "npc:") == 0) {
			id = Inv_model::member_node_id(std::atoi(spec.c_str() + 4));
			return true;
		}
		if (Container_game_object* bag = bag_of(spec)) {
			id = Inv_model::bag_node_id(bag);
			return true;
		}
		if (spec == "nearby") {
			id = spec;
			return true;
		}
		// item:KEY or item:KEY.SUBGROUP
		Inv_tab tab;
		if (spec.compare(0, 5, "item:") == 0) {
			const auto dot = spec.find('.');
			if (Inv_categories::from_key(spec.substr(5, dot == std::string::npos ? std::string::npos : dot - 5), tab)) {
				id = Inv_model::subgroup_node_id(tab, dot == std::string::npos ? std::string() : spec.substr(dot + 1));
				return true;
			}
		}
		return false;
	}

	const Mui_tree_node* find_node(const std::vector<Mui_tree_node>& list, const std::string& id) {
		for (const Mui_tree_node& n : list) {
			if (n.id == id) {
				return &n;
			}
			if (const Mui_tree_node* c = find_node(n.children, id)) {
				return c;
			}
		}
		return nullptr;
	}

	// Every item is under exactly one top-level node (besides "all") in each grouping.
	std::string check_group_once(Inv_model& m, Inv_group group) {
		const std::vector<Inv_node> nodes = m.tree(group, Inv_filter{}, "all", "carried");
		// (a category's subgroups are children of its node, so they never count twice)
		std::map<const Game_object*, int> seen;
		for (const Inv_node& n : nodes) {
			if (n.id == "all") {
				continue;
			}
			Inv_filter f;
			if (!m.node_filter(n.id, f)) {
				return "node " + n.id + " has no filter";
			}
			for (const Inv_row* r : m.view(f, Inv_sort::name)) {
				seen[r->obj]++;
			}
		}
		for (const Inv_row& r : m.rows()) {
			if (r.nearby && group != Inv_group::container) {
				continue;    // Only the Container grouping lists the containers on the ground.
			}
			const int k = seen[r.obj];
			if (k != 1) {
				return r.name + " listed " + std::to_string(k) + " times";
			}
		}
		return std::string();
	}

	void gump_command(const std::string& rest) {
		Game_window*       gwin = Game_window::get_instance();
		Gump_manager*      gm   = gwin->get_gump_man();
		std::istringstream args(rest);
		std::string        sub;
		args >> sub;
		Inventory_gump* g    = gm->find_inventory();
		auto            fail = [&](const std::string& why) {
            report(false, "inv-gump " + rest, why);
		};
		if (sub == "open") {
			gm->open_inventory();
			return;
		}
		if (sub == "toggle") {
			gm->toggle_inventory();
			return;
		}
		if (sub == "close") {
			gm->close_inventory();
			return;
		}
		if (sub == "expect-open") {
			std::string want;
			args >> want;
			report((g != nullptr) == (want == "yes"), "inv-gump open " + want, g ? "open" : "closed");
			return;
		}
		if (sub == "pause-mode") {
			std::string want;
			args >> want;
			gm->set_gumps_dont_pause_game(want == "off");
			return;
		}
		if (sub == "expect-paused") {
			std::string want;
			args >> want;
			const bool paused = gwin->get_tqueue()->is_paused();
			report(paused == (want == "yes"), "inv-gump game paused " + want, paused ? "paused" : "running");
			return;
		}
		if (sub == "free-avatar") {
			// A new game may start with the Avatar held (dont_move), which
			// makes the engine ignore the mouse: let it go for the input tests.
			if (Actor* avatar = gwin->get_main_actor()) {
				avatar->clear_flag(Obj_flags::dont_move);
				avatar->clear_flag(Obj_flags::dont_render);
			}
			return;
		}
		if (sub == "open-classic") {
			// The classic gump of a member or bag, for the drop targets.
			std::string spec;
			args >> spec;
			if (Actor* actor = member_of(spec)) {
				actor->show_inventory();
			} else if (Container_game_object* bag = bag_of(spec)) {
				bag->show_gump();
			} else {
				fail("unknown target");
			}
			return;
		}
		if (sub == "open-shape") {
			// open-shape bag:LABEL SHAPE: the bag's gump with another gump shape (gump_info tests).
			std::string spec;
			int         shape = -1;
			args >> spec >> shape;
			if (Container_game_object* bag = bag_of(spec)) {
				gm->add_gump(bag, shape);
			} else {
				fail("unknown bag");
			}
			return;
		}
		if (sub == "open-stats") {
			// open-stats npc:N: the member's stats window (as its paperdoll's heart opens it).
			std::string spec;
			args >> spec;
			if (Actor* actor = member_of(spec)) {
				gm->add_gump(actor, game->get_shape("gumps/statsdisplay"));
			} else {
				fail("unknown member");
			}
			return;
		}
		if (sub == "expect-tick") {
			// expect-tick SPEC yes|no: the open gump closes by a tick (its checkmark,
			// or the themed skin's tick), not by an X.
			std::string spec;
			std::string want;
			args >> spec >> want;
			Gump* cg = Inv_test::gump_of(spec);
			if (!cg) {
				fail("no gump " + spec);
				return;
			}
			gwin->set_all_dirty();
			gwin->paint();
			bool has_check = false;
			for (auto* elem : cg->get_elems()) {
				has_check = has_check || dynamic_cast<Checkmark_button*>(elem) != nullptr;
			}
			const bool tick = has_check && (!cg->skin || cg->skin->drew_tick());
			report(tick == (want == "yes"), "inv-gump tick " + spec + " " + want,
				   !has_check ? "no checkmark"
				   : tick     ? "tick"
							  : "drawn as an X");
			return;
		}
		if (sub == "expect-picture-centred" || sub == "expect-list-title" || sub == "expect-picture-side") {
			// expect-picture-centred bag:LABEL: the themed list view's picture is level with the
			// middle of its window (1 pixel), beside it and clear of it. expect-picture-side
			// bag:LABEL left|right: which side. expect-list-title bag:LABEL TEXT: its title bar text.
			std::string spec;
			args >> spec;
			auto* lg = dynamic_cast<Container_list_gump*>(Inv_test::gump_of(spec));
			if (!lg) {
				fail("no list view " + spec);
				return;
			}
			gwin->set_all_dirty();
			gwin->paint();
			if (sub == "expect-list-title") {
				std::string text;
				std::getline(args, text);
				const auto b = text.find_first_not_of(' ');
				text         = b == std::string::npos ? std::string() : text.substr(b);
				report(lg->title_text() == text, "inv-gump list title " + text, lg->title_text());
				return;
			}
			if (sub == "expect-picture-side") {
				std::string want;
				args >> want;
				report(lg->picture_side_left() == (want == "left"), "inv-gump picture side " + want,
					   lg->picture_side_left() ? "left" : "right");
				return;
			}
			int      pc = 0;
			int      wc = 0;
			TileRect body;
			TileRect window;
			if (!lg->picture_centres_y(pc, wc) || !lg->picture_rects(body, window)) {
				fail("not themed");
				return;
			}
			const bool clear = body.x + body.w <= window.x || body.x >= window.x + window.w;
			report(std::abs(pc - wc) <= 1 && clear, "inv-gump picture centred " + spec,
				   "centre " + std::to_string(pc) + " window " + std::to_string(wc) + ", picture x " + std::to_string(body.x) + "+"
						   + std::to_string(body.w) + " window x " + std::to_string(window.x) + "+" + std::to_string(window.w));
			return;
		}
		if (sub == "cv-tree-click" || sub == "cv-tree-toggle" || sub == "cv-expect") {
			// cv-tree-click LIST NODE: a real click on the node's row in the list view's tree
			// (cv-tree-toggle: on its +/- box); NODE is bag:LABEL or "top". cv-expect LIST
			// what ...: nodes N | open NODE yes|no | selected NODE | shows NODE | rows N | no-arrows
			// | no-paging | inside | scrolls yes|no | has-box NODE yes|no.
			std::string spec;
			args >> spec;
			auto* lg = dynamic_cast<Container_list_gump*>(Inv_test::gump_of(spec));
			if (!lg) {
				fail("no list view " + spec);
				return;
			}
			gwin->set_all_dirty();
			gwin->paint();
			auto node_id = [&](const std::string& what) {
				Container_game_object* bag = bag_of(what);
				return bag ? lg->tree_node_of(bag) : std::string();
			};
			if (sub != "cv-expect") {
				std::string what;
				args >> what;
				const std::string id = node_id(what);
				int               gx = 0;
				int               gy = 0;
				if (id.empty() || !lg->tree_centre(id, sub == "cv-tree-toggle", gx, gy) || !click_game(lg, gx, gy)) {
					fail("node not shown: " + what);
				}
				return;
			}
			std::string what;
			args >> what;
			if (what == "nodes") {
				int want = 0;
				args >> want;
				report(lg->tree_node_count() == want, "cv nodes " + std::to_string(want), std::to_string(lg->tree_node_count()));
			} else if (what == "open" || what == "has-box") {
				std::string node;
				std::string yes;
				args >> node >> yes;
				const std::string id  = node_id(node);
				int               gx  = 0;
				int               gy  = 0;
				const bool        got = what == "open" ? lg->tree_is_open(id) : lg->tree_centre(id, true, gx, gy);
				report(!id.empty() && got == (yes == "yes"), "cv " + what + " " + node + " " + yes, got ? "yes" : "no");
			} else if (what == "selected" || what == "shows") {
				std::string node;
				args >> node;
				Container_game_object* bag = bag_of(node);
				const std::string      id  = node_id(node);
				const bool             ok  = what == "selected" ? (!id.empty() && lg->tree_selected() == id)
																: (bag != nullptr && lg->get_container() == bag);
				report(ok, "cv " + what + " " + node,
					   what == "selected" ? lg->tree_selected() : (lg->get_container() ? lg->get_container()->get_name() : "none"));
			} else if (what == "rows") {
				int want = 0;
				args >> want;
				report(lg->list_count() == want, "cv rows " + std::to_string(want), std::to_string(lg->list_count()));
			} else if (what == "proportions") {
				std::string why;
				const bool  ok = lg->proportions_ok(why);
				report(ok, "cv proportions (column rule, control-height rows)", why);
			} else if (what == "inside") {
				std::string why;
				const bool  ok = lg->layout_inside(why);
				report(ok, "cv title, tree, list and detail inside the window, picture clear of it", why);
			} else if (what == "no-arrows") {
				report(!lg->arrows_reachable(), "cv no page arrows", lg->arrows_reachable() ? "arrow reachable" : "none");
			} else if (what == "no-paging") {
				report(!lg->paging_text_shown(), "cv no paging text", lg->paging_text_shown() ? "shown" : "none");
			} else if (what == "scrolls") {
				std::string yes;
				args >> yes;
				report(lg->list_scrolls() == (yes == "yes"), "cv list scrolls " + yes, lg->list_scrolls() ? "yes" : "no");
			} else {
				fail("unknown cv-expect " + what);
			}
			return;
		}
		if (sub == "expect-no-strip") {
			// expect-no-strip: every container gump picture of the game (its checkmark's strip cleared
			// as the themed views clear it) has no pixel of the strip's colours left in the strip's rows.
			std::set<int>      seen;
			std::ostringstream bad;
			int                checked    = 0;
			int                with_strip = 0;
			for (int sh = 0; sh < 1400; sh++) {
				const ShapeID base(sh, 0, SF_SHAPES_VGA);
				const int     gump = base.get_info().get_gump_shape();
				if (gump < 0 || !seen.insert(gump).second) {
					continue;
				}
				bool      has  = false;
				const int left = Container_list_gump::strip_leftover(gump, has);
				if (left < 0) {
					continue;
				}
				checked++;
				with_strip += has ? 1 : 0;
				if (left > 0) {
					bad << " gump " << gump << " (shape " << sh << "): " << left << ";";
				}
			}
			report(checked > 0 && bad.str().empty(),
				   "inv-gump no strip pixels left in " + std::to_string(checked) + " container pictures ("
						   + std::to_string(with_strip) + " with a strip)",
				   bad.str());
			return;
		}
		if (sub == "close-classic") {
			std::string spec;
			args >> spec;
			if (Gump* cg = classic_gump(spec)) {
				gm->close_gump(cg);
			}
			return;
		}
		if (sub == "click-close-classic") {
			// click-close-classic SPEC: a real click on the themed title bar's X of the classic gump,
			// or on its tick (checkmark) when it has no X.
			std::string spec;
			args >> spec;
			Gump* cg = classic_gump(spec);
			int   gx = 0;
			int   gy = 0;
			gwin->set_all_dirty();    // The X's place is set when the gump paints.
			gwin->paint();
			if (!cg) {
				fail("no such gump");
			} else if (!cg->close_centre(gx, gy) && !checkmark_centre(cg, gx, gy)) {
				fail("no X or tick on " + spec);
			} else if (!click_game(cg, gx, gy)) {
				fail("unmappable");
			}
			return;
		}
		if (sub == "wheel-classic") {
			// wheel-classic SPEC DY: a mouse wheel turn over the middle of the classic gump (DY < 0 scrolls down).
			std::string spec;
			int         dy = 0;
			args >> spec >> dy;
			Gump* cg = classic_gump(spec);
			float wx;
			float wy;
			if (!cg) {
				fail("no such gump");
			} else if (!Mui_selftest::game_to_window(
							   cg, cg->get_rect().x + cg->get_rect().w / 2, cg->get_rect().y + cg->get_rect().h / 2, wx, wy)) {
				fail("unmappable");
			} else {
				Mui_selftest::wheel_window(wx, wy, dy);
			}
			return;
		}
		if (sub == "expect-pad-navigable") {
			// expect-pad-navigable SPEC yes|no: does the classic gump take pad actions (themed only)?
			std::string spec;
			std::string want;
			args >> spec >> want;
			Gump*      cg  = classic_gump(spec);
			const bool nav = cg && cg->pad_navigable();
			report(cg && nav == (want == "yes"), "inv-gump pad-navigable " + spec + " " + want,
				   cg ? (nav ? "yes" : "no") : "not open");
			return;
		}
		if (sub == "pointer-to") {
			// pointer-to SPEC LABEL: press the pad's d-pad over the classic gump, each time towards
			// the labelled item, until the pointer is on it; fails after 24 presses.
			std::string spec;
			std::string label;
			args >> spec >> label;
			Gump*        cg   = classic_gump(spec);
			Game_object* want = labelled(label);
			bool         ok   = false;
			// Where the item is: the gump's own hit test on a grid.
			int        wx    = 0;
			int        wy    = 0;
			bool       found = false;
			const auto r     = cg ? cg->get_rect() : TileRect(0, 0, 0, 0);
			for (int py = r.y; cg && want && py < r.y + r.h && !found; py += 2) {
				for (int px = r.x; px < r.x + r.w && !found; px += 2) {
					if (cg->find_object(px, py) == want) {
						wx    = px;
						wy    = py;
						found = true;
					}
				}
			}
			// Then the d-pad, always towards it.
			for (int i = 0; found && i < 24; i++) {
				int lx = 0;
				int ly = 0;
				gm->map_game_to_gump(cg, Mouse::mouse()->get_mousex(), Mouse::mouse()->get_mousey(), lx, ly);
				if (cg->find_object(lx, ly) == want) {
					ok = true;
					break;
				}
				const int dx = wx - lx;
				const int dy = wy - ly;
				using Pad_logic::Win_action;
				cg->pad_action(
						std::abs(dy) >= std::abs(dx) ? (dy < 0 ? Win_action::up : Win_action::down)
													 : (dx < 0 ? Win_action::left : Win_action::right));
			}
			report(ok, "inv-gump pointer-to " + spec + " " + label, ok ? "on it" : "not reached");
			return;
		}
		if (sub == "expect-pointer-over") {
			// expect-pointer-over SPEC: the game pointer is over the classic gump, so a wheel turn reaches it
			// and not the world scroll (the non-modal wheel path reads this position).
			std::string spec;
			args >> spec;
			Gump* cg = classic_gump(spec);
			Gump* at = cg ? Game_window::get_instance()->get_gump_man()->find_gump(
									Mouse::mouse()->get_mousex(), Mouse::mouse()->get_mousey())
						  : nullptr;
			report(cg && at == cg, "inv-gump expect-pointer-over " + spec, at ? "over a gump" : "not over the gump");
			return;
		}
		if (sub == "expect-classic") {
			// expect-classic SPEC yes|no: is the classic gump of the member or bag open?
			std::string spec;
			std::string want;
			args >> spec >> want;
			const bool open = classic_gump(spec) != nullptr;
			report(open == (want == "yes"), "inv-gump classic " + spec + " " + want, open ? "open" : "closed");
			return;
		}
		if (sub == "container-view") {
			// container-view picture|list|modern: how containers open (as the Options row sets it).
			std::string mode;
			args >> mode;
			const auto view = Gump_manager::container_view_from_name(mode);
			gm->set_container_view(view);
			config->set("config/gameplay/container_view", Gump_manager::container_view_name(view), true);
			return;
		}
		if (sub == "expect-skin" || sub == "expect-skin-layer") {
			// expect-skin SPEC|inventory OPACITY: the window opacity of a themed gump's skin.
			// expect-skin-layer SPEC|inventory bg|fg opaque|clear: the pixel just inside the
			// left edge of its panel is drawn in the panel layer or in the text layer.
			std::string spec;
			args >> spec;
			Gump* target = spec == "inventory" ? static_cast<Gump*>(g) : classic_gump(spec);
			if (!target || !target->skin) {
				fail("no themed gump " + spec);
				return;
			}
			Gump_skin& sk = *target->skin;
			if (sub == "expect-skin") {
				int want = 0;
				args >> want;
				report(sk.get_opacity() == want, "inv-gump skin opacity " + rest, std::to_string(sk.get_opacity()));
				return;
			}
			std::string which;
			std::string want;
			args >> which >> want;
			const TileRect panel = sk.to_skin(sk.get_panel());
			const int      px    = sk.pixel(which == "bg", panel.x + 3, panel.y + panel.h / 2);
			report((px >= 0 && px != 255) == (want == "opaque"), "inv-gump skin layer " + rest, std::to_string(px));
			return;
		}
		if (sub == "expect-skin-sizes") {
			// expect-skin-sizes SPEC|inventory: a themed gump's panel layer (below 100% opacity) is as big
			// as its main skin layer, and both are as big as the skin says.
			std::string spec;
			args >> spec;
			Gump* target = spec == "inventory" ? static_cast<Gump*>(g) : classic_gump(spec);
			if (!target || !target->skin) {
				fail("no themed gump " + spec);
				return;
			}
			Gump_skin&     sk = *target->skin;
			Game_window*   gw = Game_window::get_instance();
			Image_buffer8* fg = gw->get_layer_ibuf(sk.get_layer());
			Image_buffer8* bg = sk.get_bg_layer() >= 0 ? gw->get_layer_ibuf(sk.get_bg_layer()) : nullptr;
			const bool     ok = fg
							&& (sk.get_bg_layer() < 0
								|| (bg && bg->get_width() == fg->get_width() && bg->get_height() == fg->get_height()));
			report(ok, "inv-gump skin sizes " + spec,
				   fg ? (std::to_string(fg->get_width()) + "x" + std::to_string(fg->get_height()) + " vs "
						 + (bg ? std::to_string(bg->get_width()) + "x" + std::to_string(bg->get_height())
							   : std::string("no panel layer")))
					  : "no layer");
			return;
		}
		if (sub == "expect-filter") {
			// expect-filter SPEC|none: the bag the screen is filtered to.
			std::string spec;
			args >> spec;
			Game_object* want = spec == "none" ? nullptr : bag_of(spec);
			report(g && g->get_bag_filter() == want && (spec == "none" || want), "inv-gump filter " + spec,
				   g ? (g->get_bag_filter() ? "a bag" : "none") : "screen closed");
			return;
		}
		if (sub == "move-classic") {
			std::string spec;
			int         mx = 0;
			int         my = 0;
			args >> spec >> mx >> my;
			if (Gump* cg = classic_gump(spec)) {
				cg->set_pos(mx, my);
			} else {
				fail("no such gump");
			}
			return;
		}
		if (!g) {
			fail("the screen is not open");
			return;
		}
		if (sub == "move") {
			int mx = 0;
			int my = 0;
			args >> mx >> my;
			g->set_pos(mx, my);
		} else if (sub == "expect-pos") {
			int mx = 0;
			int my = 0;
			args >> mx >> my;
			report(g->get_x() == mx && g->get_y() == my, "inv-gump at " + std::to_string(mx) + "," + std::to_string(my),
				   std::to_string(g->get_x()) + "," + std::to_string(g->get_y()));
		} else if (sub == "note-pos") {
			noted_x = g->get_x();
			noted_y = g->get_y();
		} else if (sub == "expect-delta") {
			// The window moved by about (dx, dy) of game pixels since `note-pos`.
			int dx  = 0;
			int dy  = 0;
			int tol = 2;
			args >> dx >> dy >> tol;
			const int ax = g->get_x() - noted_x;
			const int ay = g->get_y() - noted_y;
			report(std::abs(ax - dx) <= tol && std::abs(ay - dy) <= tol,
				   "inv-gump moved by " + std::to_string(dx) + "," + std::to_string(dy),
				   std::to_string(ax) + "," + std::to_string(ay));
		} else if (sub == "tab") {
			std::string key;
			args >> key;
			Inv_tab tab;
			if (inv_tab_from(key, tab)) {
				g->set_tab(tab);
			} else {
				fail("unknown tab");
			}
		} else if (sub == "group-by") {
			std::string key;
			args >> key;
			if (key != "companion" && key != "item" && key != "container") {
				fail("unknown grouping");
			} else {
				g->set_group(Inv_groups::from_key(key));
			}
		} else if (sub == "expect-group") {
			std::string key;
			args >> key;
			report(key == Inv_groups::key(g->get_group()), "inv-gump group " + key, Inv_groups::key(g->get_group()));
		} else if (sub == "tree-select" || sub == "tree-click" || sub == "tree-toggle") {
			// tree-select SPEC: select the node; tree-click SPEC: a real click on its row;
			// tree-toggle SPEC: a real click on its +/- box.
			std::string spec;
			std::string id;
			args >> spec;
			if (!node_of(spec, id)) {
				fail("unknown node");
			} else if (sub == "tree-select") {
				if (!g->select_node(id)) {
					fail("no such node in the tree");
				}
			} else {
				int gx = 0;
				int gy = 0;
				if (!g->tree_centre(id, sub == "tree-toggle", gx, gy) || !click_game(g, gx, gy)) {
					fail("node not shown");
				}
			}
		} else if (sub == "expect-node") {
			std::string spec;
			std::string id;
			args >> spec;
			if (spec != "none" && !node_of(spec, id)) {
				fail("unknown node");
			} else {
				report(g->get_node() == id, "inv-gump node " + spec, g->get_node().empty() ? "<none>" : g->get_node());
			}
		} else if (sub == "expect-tree") {
			// expect-tree SPEC open|closed|shown|count N: a node's state in the sidebar tree.
			std::string spec;
			std::string what;
			int         want = 0;
			args >> spec >> what >> want;
			std::string     id;
			const Mui_tree* t = g->get_tree();
			if (!node_of(spec, id) || !t) {
				fail("unknown node");
				return;
			}
			const Mui_tree_node* n = find_node(t->get_nodes(), id);
			if (what == "open" || what == "closed") {
				report(n && t->is_open(id) == (what == "open"), "inv-gump tree " + spec + " " + what,
					   n ? (t->is_open(id) ? "open" : "closed") : "missing");
			} else if (what == "count") {
				report(n && n->count == want, "inv-gump tree " + spec + " count " + std::to_string(want),
					   n ? std::to_string(n->count) : "missing");
			} else {
				report((n != nullptr) == (what == "shown"), "inv-gump tree " + spec + " " + what, n ? "in the tree" : "missing");
			}
		} else if (sub == "swipe-tree" || sub == "wheel-tree") {
			// swipe-tree DY: a trackpad two-finger swipe over the sidebar tree (fractional wheel events, DY in
			// notches, > 0 up). wheel-tree DY: one mouse wheel notch there.
			float dy = 0;
			args >> dy;
			gwin->paint();    // The layout is set when the gump paints.
			const TileRect r = g->side_game_rect();
			float          wx;
			float          wy;
			if (!Mui_selftest::game_to_window(g, r.x + r.w / 2, r.y + r.h / 2, wx, wy)) {
				report(false, "inv-gump " + sub, "unmappable");
			} else if (sub == "swipe-tree") {
				Mui_selftest::swipe_window(wx, wy, 0, dy);
			} else {
				Mui_selftest::wheel_window(wx, wy, int(dy));
			}
		} else if (sub == "expect-tree-scroll") {
			// expect-tree-scroll 0|down: the sidebar tree is at the top, or scrolled down.
			std::string want;
			args >> want;
			const int s = g->get_tree_scroll();
			report((s > 0 ? "down" : "0") == want, "inv-gump tree scroll " + want, std::to_string(s));
		} else if (sub == "expect-tree-top") {
			// The number of top-level nodes (with "all").
			int want = 0;
			args >> want;
			const int got = g->get_tree() ? int(g->get_tree()->get_nodes().size()) : -1;
			report(got == want, "inv-gump tree top " + std::to_string(want), std::to_string(got));
		} else if (sub == "expect-subgroup") {
			// expect-subgroup KEY|none: the subgroup the screen is filtered to.
			std::string key;
			args >> key;
			const std::string got = g->get_subgroup();
			report(got == (key == "none" ? std::string() : key), "inv-gump subgroup " + key, got.empty() ? "none" : got);
		} else if (sub == "expect-action") {
			// expect-action NAME yes|no: the selected row allows the action.
			std::string name;
			std::string want;
			args >> name >> want;
			bool       ok     = false;
			const auto action = action_from(name, ok);
			if (!ok) {
				fail("unknown action");
			} else {
				const bool got = g->selected_allows(action);
				report(got == (want == "yes"), "inv-gump action " + name + " " + want, got ? "yes" : "no");
			}
		} else if (sub == "expect-nearby") {
			std::string want;
			args >> want;
			report(g->get_nearby() == (want == "yes"), "inv-gump nearby " + want, g->get_nearby() ? "yes" : "no");
		} else if (sub == "nearby-radius") {
			int tiles = 0;
			args >> tiles;
			g->set_nearby_radius(tiles);
		} else if (sub == "expect-nearby-containers") {
			// expect-nearby-containers N: containers on the ground within reach.
			int want = 0;
			args >> want;
			g->refresh_now();
			report(int(g->get_model().nearby().size()) == want, "inv-gump nearby containers " + std::to_string(want),
				   std::to_string(g->get_model().nearby().size()));
		} else if (sub == "expect-nearby-has") {
			// expect-nearby-has LABEL yes|no: a container made with inv-new is among them.
			std::string label;
			std::string want;
			args >> label >> want;
			bool         found = false;
			Game_object* obj   = labelled(label);
			g->refresh_now();
			for (const Inv_nearby& n : g->get_model().nearby()) {
				found = found || n.cont == obj;
			}
			report(found == (want == "yes"), "inv-gump nearby has " + label + " " + want, found ? "yes" : "no");
		} else if (sub == "expect-group-once") {
			// In every grouping each item is listed under exactly one top-level node.
			Inv_model m;
			m.collect();
			std::string why;
			for (const Inv_group grp : {Inv_group::companion, Inv_group::item, Inv_group::container}) {
				const std::string w = check_group_once(m, grp);
				if (!w.empty() && why.empty()) {
					why = std::string(Inv_groups::key(grp)) + ": " + w;
				}
			}
			report(why.empty(), "inv-gump every item once per grouping (" + std::to_string(m.rows().size()) + " items)", why);
		} else if (sub == "expect-label-fits") {
			std::string why;
			report(g->labels_fit(why), "inv-gump labels fit", why);
		} else if (sub == "member") {
			std::string who;
			args >> who;
			g->set_member(who == "all" ? -1 : std::atoi(who.c_str()));
		} else if (sub == "sort") {
			std::string key;
			std::string dir;
			args >> key >> dir;
			Inv_sort sort = Inv_sort::name;
			if (key == "weight") {
				sort = Inv_sort::weight;
			} else if (key == "who") {
				sort = Inv_sort::who;
			} else if (key == "quantity") {
				sort = Inv_sort::quantity;
			}
			g->set_sort(sort, dir == "desc");
		} else if (sub == "search") {
			std::string text;
			std::getline(args, text);
			const auto b = text.find_first_not_of(' ');
			text         = b == std::string::npos ? std::string() : text.substr(b);
			g->set_search(text == "none" ? std::string() : text);
		} else if (sub == "select") {
			std::string label;
			args >> label;
			g->select(labelled(label));
		} else if (sub == "expect-selected") {
			std::string label;
			args >> label;
			Game_object* want = label == "none" ? nullptr : labelled(label);
			report(g->selected() == want, "inv-gump selected " + label, g->selected() ? "something else" : "none");
		} else if (sub == "expect-rows") {
			int want = 0;
			args >> want;
			report(int(g->view().size()) == want, "inv-gump rows " + std::to_string(want), std::to_string(g->view().size()));
		} else if (sub == "expect-tab") {
			std::string key;
			int         want = 0;
			args >> key >> want;
			Inv_tab tab;
			if (!inv_tab_from(key, tab)) {
				fail("unknown tab");
			} else {
				report(g->tab_count(tab) == want, "inv-gump tab " + key + " count " + std::to_string(want),
					   std::to_string(g->tab_count(tab)));
			}
		} else if (sub == "expect-current-tab") {
			std::string key;
			args >> key;
			report(std::string(Inv_categories::key(g->get_tab())) == key, "inv-gump current tab " + key,
				   Inv_categories::key(g->get_tab()));
		} else if (sub == "expect-first") {
			std::string label;
			args >> label;
			const bool ok = !g->view().empty() && g->view().front()->obj == labelled(label);
			report(ok, "inv-gump first row " + label, g->view().empty() ? "<empty>" : g->view().front()->name);
		} else if (sub == "expect-member") {
			int want = -1;
			args >> want;
			report(g->get_member() == want, "inv-gump member " + std::to_string(want), std::to_string(g->get_member()));
		} else if (sub == "expect-pad") {
			// expect-pad held NAME|none, to N, pick ACTION|none (what the pad's X and Y hold).
			std::string what;
			std::string want;
			args >> what;
			std::getline(args, want);
			const auto b = want.find_first_not_of(' ');
			want         = b == std::string::npos ? std::string() : want.substr(b);
			std::string got;
			if (what == "held") {
				got = g->pad_held_name();
				if (got.empty()) {
					got = "none";
				}
			} else if (what == "to") {
				got = std::to_string(g->pad_held_to());
			} else if (what == "pick") {
				got = g->pad_pick_name();
				if (got.empty()) {
					got = "none";
				}
			}
			report(got == want, "inv-gump pad " + what + " " + want, got);
		} else if (sub == "expect-status") {
			std::string text;
			std::getline(args, text);
			const auto b = text.find_first_not_of(' ');
			text         = b == std::string::npos ? std::string() : text.substr(b);
			report(g->status_text() == text, "inv-gump status " + text, g->status_text());
		} else if (sub == "act") {
			// Run an action on the selected row: act ACTION [TARGET-INDEX [QTY]].
			std::string name;
			int         to  = -1;
			int         qty = 0;
			args >> name >> to >> qty;
			bool       ok     = false;
			const auto action = action_from(name, ok);
			if (!ok) {
				fail("unknown action");
			} else {
				last_result = g->perform(action, to, qty);
				std::cout << "MUI-TEST info inv-gump act " << rest << " -> " << (last_result.ok ? "ok" : "fail") << ' '
						  << Inv_names::fail_name(last_result.reason) << std::endl;
			}
		} else if (sub == "expect-tree-box") {
			// The sidebar tree's +/- box is the shared size (Mui_tree::box_size of a row).
			const Mui_tree* t = g->get_tree();
			gwin->set_all_dirty();
			gwin->paint();
			const int row  = std::max(1, int(std::lround(32 * g->ui_scale())));
			const int want = Mui_tree::box_size(row);
			report(t && t->get_box_px() == want, "inv-gump tree-box " + std::to_string(want),
				   t ? std::to_string(t->get_box_px()) : "no tree");
		} else if (sub == "expect-focus-walk") {
			// Tab alone reaches search, Group by, Sort, the tree, the list and the X, and comes round.
			std::set<std::string> seen;
			const auto            start = g->get_focus();
			for (int i = 0; i < 8; i++) {
				g->key_for_test(SDLK_TAB);
				seen.insert(Inventory_gump::focus_name(g->get_focus()));
				if (g->get_focus() == start) {
					break;
				}
			}
			std::string missing;
			for (const char* want : {"search", "group", "sort", "tree", "list", "close"}) {
				if (!seen.count(want)) {
					missing += std::string(" ") + want;
				}
			}
			report(missing.empty() && g->get_focus() == start, "inv-gump focus-walk",
				   missing.empty() ? "did not come round" : missing);
		} else if (sub == "key") {
			// key NAME: a key to the screen as it would get it (tab, return, escape, up, down, left, right, space).
			std::string name;
			args >> name;
			const SDL_Keycode k = name == "tab"      ? SDLK_TAB
								  : name == "return" ? SDLK_RETURN
								  : name == "escape" ? SDLK_ESCAPE
								  : name == "up"     ? SDLK_UP
								  : name == "down"   ? SDLK_DOWN
								  : name == "left"   ? SDLK_LEFT
								  : name == "right"  ? SDLK_RIGHT
													 : SDLK_SPACE;
			g->key_for_test(k);
		} else if (sub == "expect-min-hit-size") {
			// Every control is at least the minimum hit target (32 reference pixels, 24 display pixels).
			gwin->set_all_dirty();
			gwin->paint();
			const int   min = std::max(24, int(std::lround(32 * g->ui_scale())) - 1);
			std::string small;
			const auto  rects = g->focus_rects();
			for (const auto& [id, r] : rects) {
				if (r.w < min || r.h < min) {
					small += " " + id + " " + std::to_string(r.w) + "x" + std::to_string(r.h);
				}
			}
			report(small.empty() && !rects.empty(), "inv-gump min-hit-size " + std::to_string(min), small);
		} else if (sub == "expect-list") {
			// expect-list open|closed: the Group by or Sort list.
			std::string want;
			args >> want;
			report(g->group_list_open() == (want == "open"), "inv-gump list " + want, g->group_list_open() ? "open" : "closed");
		} else if (sub == "expect-sort") {
			// expect-sort KEY asc|desc
			std::string key;
			std::string dir;
			args >> key >> dir;
			const Inv_sort s   = g->get_sort();
			const char*    got = s == Inv_sort::name     ? "name"
								 : s == Inv_sort::weight ? "weight"
								 : s == Inv_sort::who    ? "who"
														 : "quantity";
			const bool     ok  = key == got && (dir == "desc") == g->is_descending();
			report(ok, "inv-gump sort " + key + " " + dir, std::string(got) + (g->is_descending() ? " desc" : " asc"));
		} else if (sub == "expect-focus") {
			std::string want;
			args >> want;
			report(want == Inventory_gump::focus_name(g->get_focus()), "inv-gump focus " + want,
				   Inventory_gump::focus_name(g->get_focus()));
		} else if (sub == "expect-popup") {
			int want = 0;
			args >> want;
			report(g->popup_open() == (want != 0), "inv-gump popup " + std::to_string(want), g->popup_open() ? "open" : "closed");
		} else if (sub == "click") {
			// A real click on a control: close | search | member | sort | tab KEY | action NAME | popup N | portrait NPC.
			std::string what;
			std::string arg;
			args >> what >> arg;
			Inventory_gump::Hit hit;
			if (what == "close") {
				hit.kind = Inventory_gump::Kind::close;
			} else if (what == "search") {
				hit.kind = Inventory_gump::Kind::search;
			} else if (what == "member") {
				hit.kind = Inventory_gump::Kind::member;
			} else if (what == "group") {
				hit.kind = Inventory_gump::Kind::group;
			} else if (what == "group-entry") {
				hit.kind = Inventory_gump::Kind::group_entry;
				hit.arg  = std::atoi(arg.c_str());
			} else if (what == "sort") {
				hit.kind = Inventory_gump::Kind::sort;
			} else if (what == "sort-entry") {
				hit.kind = Inventory_gump::Kind::sort_entry;
				hit.arg  = std::atoi(arg.c_str());
			} else if (what == "tab") {
				Inv_tab tab;
				if (!inv_tab_from(arg, tab)) {
					fail("unknown tab");
					return;
				}
				hit.kind = Inventory_gump::Kind::tab;
				hit.arg  = static_cast<int>(tab);
			} else if (what == "action") {
				bool ok  = false;
				hit.kind = Inventory_gump::Kind::action;
				hit.arg  = static_cast<int>(action_from(arg, ok));
				if (!ok) {
					fail("unknown action");
					return;
				}
			} else if (what == "popup") {
				hit.kind = Inventory_gump::Kind::popup;
				hit.arg  = std::atoi(arg.c_str());
			} else if (what == "portrait") {
				Actor* actor = member_by_npc(std::atol(arg.c_str()));
				int    gx    = 0;
				int    gy    = 0;
				if (!actor || !g->portrait_centre(actor, gx, gy) || !click_game(g, gx, gy)) {
					fail("no such portrait");
				}
				return;
			} else if (what == "row") {
				int gx = 0;
				int gy = 0;
				if (!g->row_centre(labelled(arg), gx, gy) || !click_game(g, gx, gy)) {
					fail("row not in view");
				}
				return;
			} else {
				fail("unknown control");
				return;
			}
			int gx = 0;
			int gy = 0;
			if (!g->hit_centre(hit, gx, gy) || !click_game(g, gx, gy)) {
				fail("control not shown");
			}
		} else if (sub == "click-title") {
			// A click on the title bar (should not do anything).
			const TileRect r = g->get_rect();
			click_game(g, r.x + r.w / 4, r.y + r.h / 30);
		} else if (sub == "drag-title") {
			int dx = 0;
			int dy = 0;
			args >> dx >> dy;
			const TileRect r  = g->get_rect();
			const int      sx = r.x + r.w / 10;
			const int      sy = r.y + std::max(1, r.h / 40);
			// The mouse moves (dx, dy) game pixels from a point of the title bar.
			float fwx;
			float fwy;
			float w0x;
			float w0y;
			float w1x;
			float w1y;
			if (!Mui_selftest::game_to_window(g, sx, sy, fwx, fwy) || !Mui_selftest::game_to_window(nullptr, 0, 0, w0x, w0y)
				|| !Mui_selftest::game_to_window(nullptr, dx, dy, w1x, w1y)) {
				fail("unmappable");
				return;
			}
			const float twx = fwx + (w1x - w0x);
			const float twy = fwy + (w1y - w0y);
			Mui_selftest::mouse_event(fwx, fwy, 0, 0);
			Mui_selftest::mouse_event(fwx, fwy, 1, 1);
			for (int step = 1; step <= 4; step++) {
				const float t = float(step) / 4.0f;
				Mui_selftest::mouse_event(fwx + (twx - fwx) * t, fwy + (twy - fwy) * t, 0, 1);
			}
			Mui_selftest::mouse_event(twx, twy, 2, 1);
		} else if (sub == "drag") {
			// drag LABEL to-portrait NPC | to-row LABEL | to-gump npc:N|bag:LABEL | to-world X Y
			std::string label;
			std::string where;
			args >> label >> where;
			Game_object* obj = labelled(label);
			int          fx  = 0;
			int          fy  = 0;
			if (!g->row_centre(obj, fx, fy)) {
				fail("row not in view");
				return;
			}
			bool done = false;
			if (where == "to-portrait") {
				long npc = 0;
				args >> npc;
				int tx = 0;
				int ty = 0;
				done   = g->portrait_centre(member_by_npc(npc), tx, ty) && drag_between(g, fx, fy, g, tx, ty);
			} else if (where == "to-row") {
				std::string other;
				args >> other;
				int tx = 0;
				int ty = 0;
				done   = g->row_centre(labelled(other), tx, ty) && drag_between(g, fx, fy, g, tx, ty);
			} else if (where == "to-gump") {
				std::string spec;
				args >> spec;
				Gump* target = classic_gump(spec);
				if (target) {
					const TileRect r = target->get_rect();
					done             = drag_between(g, fx, fy, target, r.x + r.w / 2, r.y + r.h / 2);
				}
			} else if (where == "to-title") {
				const TileRect r = g->get_rect();
				done             = drag_between(g, fx, fy, g, r.x + r.w / 10, r.y + std::max(1, r.h / 40));
			} else if (where == "to-world") {
				int tx = 0;
				int ty = 0;
				args >> tx >> ty;
				done = drag_between(g, fx, fy, nullptr, tx, ty);
			}
			if (!done) {
				fail("could not drag");
			}
		} else if (sub == "remember-size") {
			last_width = g->get_rect().w;
		} else if (sub == "expect-size-ratio") {
			// The width now over the remembered one, in percent, between MIN and MAX.
			int lo = 0;
			int hi = 0;
			args >> lo >> hi;
			const int pct = last_width > 0 ? g->get_rect().w * 100 / last_width : 0;
			report(pct >= lo && pct <= hi, "inv-gump size ratio " + std::to_string(lo) + ".." + std::to_string(hi),
				   std::to_string(pct));
		} else if (sub == "menu-scale") {
			int pct = 100;
			args >> pct;
			config->set("config/gameplay/menu_scale", pct, false);
			gwin->set_all_dirty();
		} else if (sub == "expect-on-screen") {
			report(g->on_display(), "inv-gump fully on screen", "partly off screen");
		} else {
			fail("unknown subcommand");
		}
	}

	// How many pack items of a shape and frame an actor carries (readied ones do not count).
	int pack_count(Actor* npc, int shape, int frame) {
		Game_object_vector items;
		npc->get_objects(items, shape, c_any_qual, frame);
		int n = 0;
		for (Game_object* obj : items) {
			n += npc->find_readied(obj) < 0 ? 1 : 0;
		}
		return n;
	}

	int tagged_count(Actor* npc) {
		int n = 0;
		for (int i = 0; i < npc->extra_ring_count(); i++) {
			n += npc->extra_ring(i) != nullptr ? 1 : 0;
		}
		return n;
	}

	// inv-pd SUB ...: the paperdoll's ring slots and its screen.
	void paperdoll_command(const std::string& rest) {
		std::istringstream args(rest);
		std::string        sub;
		args >> sub;
		if (sub == "slots") {
			// slots N: the ring slot count (as the Options row sets it).
			int n = 2;
			args >> n;
			Actor::set_ring_slots(n);
			config->set("config/gameplay/paperdoll/ring_slots", n, false);
		} else if (sub == "wear" || sub == "expect-refused") {
			// wear LABEL SLOT npc:N / expect-refused LABEL SLOT npc:N
			std::string label;
			std::string who;
			int         slot = 0;
			args >> label >> slot >> who;
			Actor*       npc = member_of(who);
			Game_object* obj = labelled(label);
			const bool   ok  = npc && obj && npc->wear_extra_ring(obj, slot);
			report(sub == "wear" ? ok : !ok, "inv-pd " + rest, ok ? "worn" : "refused");
		} else if (sub == "wear-pack") {
			// wear-pack SLOT npc:N: the first ring of the pack that is not worn yet goes to the extra slot
			std::string who;
			int         slot = 0;
			args >> slot >> who;
			Actor* npc = member_of(who);
			bool   ok  = false;
			if (npc) {
				Game_object_vector items;
				npc->get_objects(items, c_any_shapenum, c_any_qual, c_any_framenum);
				for (Game_object* obj : items) {
					if (npc->find_readied(obj) < 0 && npc->find_extra_ring_slot(obj) < 0 && npc->wear_extra_ring(obj, slot)) {
						ok = true;
						break;
					}
				}
			}
			report(ok, "inv-pd " + rest, ok ? "worn" : "no ring to wear");
		} else if (sub == "unwear") {
			std::string who;
			int         slot = 0;
			args >> slot >> who;
			if (Actor* npc = member_of(who)) {
				npc->unwear_extra_ring(slot);
			}
		} else if (sub == "expect-ring") {
			// expect-ring npc:N SLOT LABEL|none
			std::string who;
			std::string label;
			int         slot = 0;
			args >> who >> slot >> label;
			Actor*       npc = member_of(who);
			Game_object* got = npc ? npc->extra_ring(slot) : nullptr;
			report(label == "none" ? got == nullptr : (got != nullptr && got == labelled(label)), "inv-pd " + rest,
				   got ? std::to_string(got->get_shapenum()) + "/" + std::to_string(got->get_framenum()) : "none");
		} else if (sub == "expect-ring-shape") {
			// expect-ring-shape npc:N SLOT SHAPE FRAME (SHAPE -1: none); works after a load, when labels are stale
			std::string who;
			int         slot  = 0;
			int         shape = -1;
			int         frame = -1;
			args >> who >> slot >> shape >> frame;
			Actor*       npc = member_of(who);
			Game_object* got = npc ? npc->extra_ring(slot) : nullptr;
			const bool   ok  = shape < 0 ? got == nullptr : (got && got->get_shapenum() == shape && got->get_framenum() == frame);
			report(ok, "inv-pd " + rest,
				   got ? std::to_string(got->get_shapenum()) + "/" + std::to_string(got->get_framenum()) : "none");
		} else if (sub == "expect-tagged") {
			std::string who;
			int         want = 0;
			args >> who >> want;
			Actor*    npc = member_of(who);
			const int got = npc ? tagged_count(npc) : -1;
			report(got == want, "inv-pd " + rest, std::to_string(got));
		} else if (sub == "expect-pack") {
			// expect-pack npc:N SHAPE FRAME COUNT: items of that kind in the pack (not readied)
			std::string who;
			int         shape = 0;
			int         frame = 0;
			int         want  = 0;
			args >> who >> shape >> frame >> want;
			Actor*    npc = member_of(who);
			const int got = npc ? pack_count(npc, shape, frame) : -1;
			report(got == want, "inv-pd " + rest, std::to_string(got));
		} else if (sub == "expect-sidecar") {
			std::string want;
			args >> want;
			const bool have = U7exists(GAMEDAT_PAPERDOLL);
			report(have == (want == "yes"), "inv-pd sidecar " + want, have ? "present" : "absent");
		} else if (sub == "expect-slot") {
			// expect-slot SPOT SET X Y (X Y = none: the row is not there)
			int         spot = 0;
			int         set  = 0;
			std::string xs;
			std::string ys;
			args >> spot >> set >> xs >> ys;
			const Paperdoll_slot_info* info = Gump_info::get_paperdoll_slot(spot);
			const bool                 have = info && set >= 0 && set < Paperdoll_slot_info::set_count && info->pos[set].valid;
			bool                       ok   = false;
			if (xs == "none") {
				ok = !have;
			} else {
				ok = have && info->pos[set].x == std::atoi(xs.c_str()) && info->pos[set].y == std::atoi(ys.c_str());
			}
			report(ok, "inv-pd " + rest, have ? std::to_string(info->pos[set].x) + "," + std::to_string(info->pos[set].y) : "none");
		} else if (sub == "expect-stats") {
			// expect-stats F,F,...: the stats strip fields in order
			std::string want;
			args >> want;
			std::string got;
			for (const int f : Gump_info::get_paperdoll_stats_fields()) {
				got += (got.empty() ? "" : ",") + std::to_string(f);
			}
			report(got == want, "inv-pd " + rest, got);
		} else if (sub == "expect-blocked") {
			// expect-blocked SHAPE FRAME yes|no
			int         shape = 0;
			int         frame = 0;
			std::string want;
			args >> shape >> frame >> want;
			const bool got = Gump_info::is_paperdoll_ring_blocked(shape, frame);
			report(got == (want == "yes"), "inv-pd " + rest, got ? "yes" : "no");
		} else if (sub == "sex") {
			// sex npc:N female|male
			std::string who;
			std::string which;
			args >> who >> which;
			if (Actor* npc = member_of(who)) {
				if (which == "female") {
					npc->set_type_flag(Actor::tf_sex);
				} else {
					npc->clear_type_flag(Actor::tf_sex);
				}
				npc->set_actor_shape();
			}
		} else if (sub == "open") {
			// open npc:N: the character's paperdoll, as the inventory key or a click on the portrait opens it
			std::string who;
			args >> who;
			if (Actor* npc = member_of(who)) {
				npc->show_inventory();
			}
		} else if (sub == "expect-glyph-shape") {
			// expect-glyph-shape yes|no: the pictograms and the plate come from gumps.vga shapes (patch art)
			std::string want;
			args >> want;
			bool any = false;
			for (const int key : {0, 1, 2, 3, 5, 6, 9, 10, 11, 12, 14, 15, 16, Paperdoll_glyph::ring, Paperdoll_glyph::plate}) {
				any = any || Mui_paperdoll::glyph_from_shape(key);
			}
			report(any == (want == "yes"), "inv-pd " + rest, any ? "shape art" : "code-drawn");
		} else if (sub == "expect-first-paint") {
			// expect-first-paint npc:N MS: opening the paperdoll and its first full paint take at most MS milliseconds
			// (the median of five opens; the UI budget's first paint is 40 ms)
			std::string who;
			int         want = 40;
			args >> who >> want;
			Actor*              npc = member_of(who);
			std::vector<double> ms;
			for (int i = 0; npc && i < 5; i++) {
				const auto t0 = std::chrono::steady_clock::now();
				npc->show_inventory();
				Game_window::get_instance()->set_all_dirty();
				Game_window::get_instance()->paint();
				ms.push_back(std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count());
				if (Gump* g = classic_gump(who)) {
					Game_window::get_instance()->get_gump_man()->close_gump(g);
				}
			}
			std::sort(ms.begin(), ms.end());
			const double med = ms.empty() ? -1 : ms[ms.size() / 2];
			std::cout << "MUI-TEST info paperdoll first paint " << med << " ms" << std::endl;
			report(!ms.empty() && med <= want, "inv-pd " + rest, std::to_string(med) + " ms");
		} else if (sub == "expect-themed") {
			// expect-themed npc:N yes|no: the open paperdoll is the themed one
			std::string who;
			std::string want;
			args >> who >> want;
			Gump*      g   = classic_gump(who);
			const bool got = dynamic_cast<Mui_paperdoll*>(g) != nullptr;
			report(got == (want == "yes"), "inv-pd " + rest, g ? (got ? "themed" : "stock paperdoll") : "no gump");
		} else if (sub == "expect-tiles") {
			// expect-tiles npc:N COUNT [RINGS]: the equipment tiles (and how many are ring tiles)
			std::string who;
			int         want  = 0;
			int         rings = -1;
			args >> who >> want >> rings;
			auto* pd = dynamic_cast<Mui_paperdoll*>(classic_gump(who));
			int   n  = 0;
			int   r  = 0;
			if (pd) {
				for (const auto& t : pd->tiles()) {
					n++;
					r += t.ring >= 0 ? 1 : 0;
				}
			}
			report(pd && n == want && (rings < 0 || r == rings), "inv-pd " + rest,
				   std::to_string(n) + " tiles, " + std::to_string(r) + " ring tiles");
		} else if (sub == "expect-tile") {
			// expect-tile npc:N ID LABEL|empty: ID is spotN (N = Ready_type_Exult) or ringN (extra slot N)
			std::string who;
			std::string id;
			std::string label;
			args >> who >> id >> label;
			auto*       pd  = dynamic_cast<Mui_paperdoll*>(classic_gump(who));
			bool        ok  = false;
			std::string got = "no such tile";
			if (pd) {
				for (const auto& t : pd->tiles()) {
					if ((t.ring >= 0 ? "ring" + std::to_string(t.ring) : "spot" + std::to_string(t.spot)) == id) {
						Game_object* item = pd->tile_item(t);
						got = item ? std::to_string(item->get_shapenum()) + "/" + std::to_string(item->get_framenum()) : "empty";
						ok  = label == "empty" ? item == nullptr : (item != nullptr && item == labelled(label));
					}
				}
			}
			report(ok, "inv-pd " + rest, got);
		} else if (sub == "drag-tile") {
			// drag-tile npc:N FROM TO: a real drag from one tile to another (ids as expect-tile)
			std::string who;
			std::string from;
			std::string to;
			args >> who >> from >> to;
			auto*    pd = dynamic_cast<Mui_paperdoll*>(classic_gump(who));
			TileRect a(0, 0, 0, 0);
			TileRect b(0, 0, 0, 0);
			if (pd) {
				Game_window::get_instance()->set_all_dirty();
				Game_window::get_instance()->paint();
				for (const auto& t : pd->tiles()) {
					const std::string id = t.ring >= 0 ? "ring" + std::to_string(t.ring) : "spot" + std::to_string(t.spot);
					if (id == from) {
						a = t.rect;
					}
					if (id == to) {
						b = t.rect;
					}
				}
			}
			if (!pd || a.w == 0 || b.w == 0 || !drag_between(pd, a.x + a.w / 2, a.y + a.h / 2, pd, b.x + b.w / 2, b.y + b.h / 2)) {
				report(false, "inv-pd " + rest, "could not drag");
			}
		} else if (sub == "drop-tile") {
			// drop-tile LABEL npc:N ID: the drop of an item held by the mouse on a tile (ring tiles take rings only).
			// Reports whether the gump took it; a refused item goes back to where it came from.
			std::string label;
			std::string who;
			std::string to;
			args >> label >> who >> to;
			auto*        pd  = dynamic_cast<Mui_paperdoll*>(classic_gump(who));
			Game_object* obj = labelled(label);
			bool         ok  = false;
			if (pd && obj) {
				for (const auto& t : pd->tiles()) {
					const std::string id = t.ring >= 0 ? "ring" + std::to_string(t.ring) : "spot" + std::to_string(t.spot);
					if (id != to) {
						continue;
					}
					Container_game_object* from = obj->get_owner();
					Game_object_shared     keep;
					obj->remove_this(&keep);
					ok = pd->add(obj, t.rect.x + t.rect.w / 2, t.rect.y + t.rect.h / 2);
					if (!ok && from) {
						from->add(obj, true, false);
					}
				}
			}
			report(ok, "inv-pd " + rest, ok ? "taken" : "refused");
		} else if (sub == "expect-drop-refused") {
			std::string label;
			std::string who;
			std::string to;
			args >> label >> who >> to;
			// Same as drop-tile but the refusal is the pass.
			auto*        pd  = dynamic_cast<Mui_paperdoll*>(classic_gump(who));
			Game_object* obj = labelled(label);
			bool         ok  = true;
			if (pd && obj) {
				for (const auto& t : pd->tiles()) {
					const std::string id = t.ring >= 0 ? "ring" + std::to_string(t.ring) : "spot" + std::to_string(t.spot);
					if (id != to) {
						continue;
					}
					Container_game_object* from = obj->get_owner();
					Game_object_shared     keep;
					obj->remove_this(&keep);
					ok = pd->add(obj, t.rect.x + t.rect.w / 2, t.rect.y + t.rect.h / 2);
					if (!ok && from) {
						from->add(obj, true, false);
					}
				}
			}
			report(!ok, "inv-pd " + rest, ok ? "taken" : "refused");
		} else if (sub == "expect-focus-walk") {
			// expect-focus-walk npc:N: every tile and button is reached by the four directions from the first
			std::string who;
			args >> who;
			auto* pd = dynamic_cast<Mui_paperdoll*>(classic_gump(who));
			int   n  = 0;
			if (pd) {
				Game_window::get_instance()->set_all_dirty();
				Game_window::get_instance()->paint();
			}
			const std::string missing = pd ? pd->pad_walk_missing(n) : "no themed paperdoll";
			report(pd && n > 0 && missing.empty(), "inv-pd " + rest,
				   missing.empty() ? std::to_string(n) + " targets" : "unreachable: " + missing);
		} else if (sub == "pad") {
			// pad npc:N up|down|left|right: the gamepad's direction on the paperdoll
			std::string who;
			std::string dir;
			args >> who >> dir;
			using Pad_logic::Win_action;
			const Win_action a = dir == "up"     ? Win_action::up
								 : dir == "down" ? Win_action::down
								 : dir == "left" ? Win_action::left
												 : Win_action::right;
			if (auto* pd = dynamic_cast<Mui_paperdoll*>(classic_gump(who))) {
				pd->pad_action(a);
			} else {
				report(false, "inv-pd " + rest, "no themed paperdoll");
			}
		} else if (sub == "focus") {
			// focus npc:N ID: put the gamepad focus on a tile or button
			std::string who;
			std::string id;
			args >> who >> id;
			auto* pd = dynamic_cast<Mui_paperdoll*>(classic_gump(who));
			report(pd && pd->focus_target(id), "inv-pd " + rest, pd ? "no such target" : "no themed paperdoll");
		} else if (sub == "expect-focus") {
			std::string who;
			std::string id;
			args >> who >> id;
			auto*             pd  = dynamic_cast<Mui_paperdoll*>(classic_gump(who));
			const std::string got = pd ? pd->focused_id() : "no themed paperdoll";
			report(got == id, "inv-pd " + rest, got);
		} else if (sub == "expect-stats-text") {
			// expect-stats-text npc:N CONTAINS...: the strip's text contains the words
			std::string who;
			std::string text;
			args >> who;
			std::getline(args, text);
			const auto b          = text.find_first_not_of(' ');
			text                  = b == std::string::npos ? std::string() : text.substr(b);
			auto*             pd  = dynamic_cast<Mui_paperdoll*>(classic_gump(who));
			const std::string got = pd ? pd->stats_text() : "no themed paperdoll";
			report(got.find(text) != std::string::npos, "inv-pd " + rest, got);
		} else if (sub == "expect-fit") {
			// expect-fit npc:N MAXW MAXH: the window (display pixels) is at most MAXW% x MAXH% of the display, on it,
			// and its parts keep their proportions (tile, plate and stats panel heights in step).
			std::string who;
			int         mw = 100;
			int         mh = 100;
			args >> who >> mw >> mh;
			auto*               pd = dynamic_cast<Mui_paperdoll*>(classic_gump(who));
			Mui_paperdoll::Plan L;
			int                 px  = 0;
			int                 py  = 0;
			Image_window*       iw  = Game_window::get_instance()->get_win();
			const int           dw  = iw->get_display_width();
			const int           dh  = iw->get_display_height();
			bool                ok  = pd && pd->plan(L) && pd->display_pos(px, py);
			std::string         got = "no themed paperdoll";
			if (ok) {
				got = std::to_string(L.w) + "x" + std::to_string(L.h) + " at " + std::to_string(px) + "," + std::to_string(py)
					  + " on " + std::to_string(dw) + "x" + std::to_string(dh) + ", tile " + std::to_string(L.tile) + ", plate "
					  + std::to_string(L.plate.w) + "x" + std::to_string(L.plate.h) + ", stats " + std::to_string(L.stats.w) + "x"
					  + std::to_string(L.stats.h) + ", doll x" + std::to_string(pd->doll_scale()) + ", scale "
					  + std::to_string(L.ps) + " text " + std::to_string(L.ts);
				ok = L.w * 100 <= mw * dw && L.h * 100 <= mh * dh && px >= -1 && py >= -1 && px + L.w <= dw + 1
					 && py + L.h <= dh + 1 && L.plate.h == 6 * L.pitch - L.gap && L.stats.h == 7 * L.pitch - L.gap
					 && pd->doll_scale() >= 1;
			}
			std::cout << "MUI-TEST info paperdoll fit " << got << std::endl;
			report(ok, "inv-pd " + rest, got);
		} else if (sub == "doll-scale") {
			// doll-scale npc:N: note the size multiple of this doll as last drawn (see expect-doll-scales-equal).
			std::string who;
			args >> who;
			auto* pd = dynamic_cast<Mui_paperdoll*>(classic_gump(who));
			doll_scales().push_back({pd ? pd->doll_scale() : -1, pd ? pd->doll_x() : 0, pd ? pd->doll_y() : 0});
			std::cout << "MUI-TEST info paperdoll " << who << " doll x" << (pd ? pd->doll_scale() : -1) << std::endl;
			report(pd && pd->doll_scale() >= 1, "inv-pd " + rest, pd ? std::to_string(pd->doll_scale()) : "no themed paperdoll");
		} else if (sub == "note-doll" || sub == "expect-doll-same") {
			// note-doll npc:N, then expect-doll-same npc:N: the doll's size multiple and anchor are as noted.
			std::string who;
			args >> who;
			auto*                    pd  = dynamic_cast<Mui_paperdoll*>(classic_gump(who));
			const std::array<int, 3> now = {pd ? pd->doll_scale() : -1, pd ? pd->doll_x() : 0, pd ? pd->doll_y() : 0};
			const std::string got = "x" + std::to_string(now[0]) + " at " + std::to_string(now[1]) + "," + std::to_string(now[2]);
			std::cout << "MUI-TEST info paperdoll " << who << " doll " << got << std::endl;
			if (sub == "note-doll") {
				doll_notes()[who] = now;
				report(pd && now[0] >= 1, "inv-pd " + rest, got);
			} else {
				const auto it = doll_notes().find(who);
				report(pd && it != doll_notes().end() && it->second == now, "inv-pd " + rest, got);
			}
		} else if (sub == "unready-hands") {
			// unready-hands npc:N: weapon and shield go into the backpack, as when the player takes them off.
			std::string who;
			args >> who;
			Actor* npc = member_of(who);
			int    n   = 0;
			if (npc) {
				for (const int spot : {int(lhand), int(rhand)}) {
					Game_object* obj = npc->get_readied(spot);
					if (!obj) {
						continue;
					}
					Game_object_shared keep;
					obj->remove_this(&keep);
					if (npc->get_readied(backpack) != nullptr && npc->get_readied(backpack)->add(obj, true)) {
						n++;
					}
					keep.reset();
				}
				Game_window::get_instance()->set_all_dirty();
			}
			report(npc != nullptr, "inv-pd " + rest, std::to_string(n) + " taken off");
		} else if (sub == "expect-doll-scales-equal") {
			// expect-doll-scales-equal: every doll noted since the last call was drawn at one size multiple and anchor.
			std::string got;
			bool        same = !doll_scales().empty();
			for (const auto& k : doll_scales()) {
				got += "x" + std::to_string(k[0]) + "@" + std::to_string(k[1]) + "," + std::to_string(k[2]) + " ";
				same = same && k == doll_scales().front();
			}
			doll_scales().clear();
			std::cout << "MUI-TEST info paperdoll doll scales " << got << std::endl;
			report(same, "inv-pd " + rest, got);
		} else if (sub == "expect-pos") {
			// expect-pos npc:N X Y [TOL]: the window's top left on the display
			std::string who;
			int         ex  = 0;
			int         ey  = 0;
			int         tol = 3;
			args >> who >> ex >> ey >> tol;
			auto*      pd = dynamic_cast<Mui_paperdoll*>(classic_gump(who));
			int        px = 0;
			int        py = 0;
			const bool ok = pd && pd->display_pos(px, py) && std::abs(px - ex) <= tol && std::abs(py - ey) <= tol;
			report(ok, "inv-pd " + rest, std::to_string(px) + "," + std::to_string(py));
		} else if (sub == "expect-centred") {
			// expect-centred npc:N [TOL]: the window stands in the middle of the display
			std::string who;
			int         tol = 4;
			args >> who >> tol;
			auto*               pd = dynamic_cast<Mui_paperdoll*>(classic_gump(who));
			Mui_paperdoll::Plan L;
			int                 px = 0;
			int                 py = 0;
			Image_window*       iw = Game_window::get_instance()->get_win();
			const bool          ok = pd && pd->plan(L) && pd->display_pos(px, py)
							&& std::abs(px - (iw->get_display_width() - L.w) / 2) <= tol
							&& std::abs(py - (iw->get_display_height() - L.h) / 2) <= tol;
			report(ok, "inv-pd " + rest, std::to_string(px) + "," + std::to_string(py));
		} else if (sub == "move") {
			// move npc:N DX DY: a drag of the window by display pixels (saved as a drag is)
			std::string who;
			int         dx = 0;
			int         dy = 0;
			args >> who >> dx >> dy;
			if (auto* pd = dynamic_cast<Mui_paperdoll*>(classic_gump(who))) {
				pd->move_by_display(dx, dy);
			} else {
				report(false, "inv-pd " + rest, "no themed paperdoll");
			}
		} else if (sub == "expect-saved-pos") {
			// expect-saved-pos npc:N yes|no: a place is saved for this display size
			std::string who;
			std::string want;
			args >> who >> want;
			auto*      pd   = dynamic_cast<Mui_paperdoll*>(classic_gump(who));
			int        px   = 0;
			int        py   = 0;
			const bool have = pd && pd->saved_position(px, py);
			report(pd && have == (want == "yes"), "inv-pd " + rest,
				   pd ? (have ? pd->position_key() + " = " + std::to_string(px) + "," + std::to_string(py) : "none")
					  : "no themed paperdoll");
		} else if (sub == "expect-skin-opacity") {
			// expect-skin-opacity npc:N PCT: the window's skin is drawn at this Menu opacity, with the plate and frames
			// on the faded layer and the doll on the solid one
			std::string who;
			int         want = 100;
			args >> who >> want;
			Gump*      g  = classic_gump(who);
			const bool ok = g && g->skin && g->skin->get_opacity() == want && ((want < 100) == (g->skin->get_bg_layer() >= 0));
			report(ok, "inv-pd " + rest, g && g->skin ? std::to_string(g->skin->get_opacity()) : "no skin");
		} else if (sub == "write-sidecar") {
			Actor::write_ring_sidecar();
		} else {
			report(false, "inv-pd " + rest, "unknown subcommand");
		}
	}
}    // namespace

Gump* Inv_test::gump_of(const std::string& spec) {
	Gump_manager* gm = Game_window::get_instance()->get_gump_man();
	if (spec == "inventory") {
		return gm->find_inventory();
	}
	if (spec == "shortcutbar") {    // The bar on screen: the stock shortcut bar or the custom one.
		return g_shortcutBar;
	}
	return classic_gump(spec);
}

bool Inv_test::run(const std::string& cmd, const std::string& rest) {
	if (cmd.compare(0, 4, "inv-") != 0 && cmd.compare(0, 11, "expect-inv-") != 0) {
		return false;
	}
	std::istringstream args(rest);
	if (cmd == "inv-expect-label-fits") {
		gump_command("expect-label-fits");
		return true;
	}
	if (cmd == "inv-expect-category") {
		int         shape = 0;
		int         frame = 0;
		std::string tab_text;
		args >> shape >> frame >> tab_text;
		Inv_tab want = Inv_tab::other;
		if (!tab_from_text(tab_text, want)) {
			report(false, "inv-expect-category " + rest, "unknown tab");
			return true;
		}
		const Inv_tab got = Inv_categories::categorise(shape, frame);
		report(got == want, "category " + rest, Inv_categories::key(got));
	} else if (cmd == "inv-expect-subgroup") {
		// inv-expect-subgroup SHAPE FRAME TAB KEY [QUALITY]: the subgroup the data gives an item ("none": the tab has none).
		int         shape   = 0;
		int         frame   = 0;
		int         quality = -1;
		std::string tab_text;
		std::string key;
		args >> shape >> frame >> tab_text >> key;
		if (!(args >> quality)) {
			quality = -1;
		}
		Inv_tab tab = Inv_tab::other;
		if (!tab_from_text(tab_text, tab)) {
			report(false, "inv-expect-subgroup " + rest, "unknown tab");
			return true;
		}
		const std::string got = Inv_categories::subgroup_of(shape, frame, tab, quality);
		report(got == (key == "none" ? std::string() : key), "subgroup " + rest, got.empty() ? "none" : got);
	} else if (cmd == "inv-check-all-classes") {
		check_all_classes();
	} else if (cmd == "inv-set-patch") {
		// A file read as <PATCH>/item_categories.txt; none: no patch table; default: the real <PATCH>.
		if (rest == "default") {
			Inv_categories::set_patch_override(nullptr);
		} else {
			Inv_categories::set_patch_override(rest == "none" ? "" : rest.c_str());
		}
	} else if (cmd == "inv-expect-rows") {
		// inv-expect-rows shipped|patch MIN
		std::string which;
		int         min = 0;
		args >> which >> min;
		const int got = which == "patch" ? Inv_categories::patch_rows() : Inv_categories::shipped_rows();
		report(got >= min, "inv " + which + " rows >= " + std::to_string(min), std::to_string(got));
	} else if (cmd == "inv-list") {
		list_items(rest);
	} else if (cmd == "inv-party") {
		// inv-party NPC...: put these NPCs in the party.
		long npc = 0;
		while (args >> npc) {
			Actor* actor = Game_window::get_instance()->get_npc(npc);
			if (actor && !actor->is_in_party()) {
				Game_window::get_instance()->get_party_man()->add_to_party(actor);
			}
		}
		model.collect();
		std::cout << "MUI-TEST info inv party of " << model.members().size() << std::endl;
	} else if (cmd == "inv-info") {
		model.collect();
		for (const Inv_member& m : model.members()) {
			std::cout << "MUI-TEST info inv member " << m.npc << " weight " << m.weight << " max " << m.max_weight << std::endl;
		}
	} else if (cmd == "inv-gather") {
		// inv-gather NPC...: put these NPCs on free tiles next to the Avatar.
		Game_window* gwin   = Game_window::get_instance();
		Actor*       avatar = gwin->get_main_actor();
		long         npc    = 0;
		while (args >> npc) {
			if (Actor* actor = gwin->get_npc(npc)) {
				const Tile_coord spot
						= Map_chunk::find_spot(avatar->get_tile(), 3, actor->get_shapenum(), actor->get_framenum(), 0);
				if (spot.tx != -1) {
					actor->move(spot);
				}
			}
		}
	} else if (cmd == "inv-clear") {
		// inv-clear NPC: empty a member's inventory.
		if (Actor* actor = Game_window::get_instance()->get_npc(std::atol(rest.c_str()))) {
			actor->delete_contents();
		}
		labels.clear();
		model.collect();
	} else if (cmd == "inv-new") {
		make_item(args);
	} else if (cmd == "inv-do") {
		if (!do_action(rest)) {
			report(false, "inv-do " + rest, "unknown action");
		}
	} else if (cmd == "inv-expect-result") {
		// inv-expect-result ok | REASON
		const std::string got = last_result.ok ? "ok" : Inv_names::fail_name(last_result.reason);
		report(got == rest, "inv result " + rest, got);
	} else if (cmd == "inv-pickup") {
		// inv-pickup LABEL npc:N: drop the item on a party member, the path of dragging it onto them.
		std::string label;
		std::string who;
		args >> label >> who;
		Game_object*       obj    = labelled(label);
		Actor*             member = member_of(who);
		Game_object_shared keep;
		if (obj && member && obj->get_owner() == nullptr) {
			obj->remove_this(&keep);    // Lifted off the ground, as the drag does.
		}
		const bool ok = obj && member && member->drop(obj);
		report(ok, "inv-pickup " + rest, ok ? "taken" : "refused");
		model.collect();
	} else if (cmd == "inv-purse-file") {
		// inv-purse-file PATH | off | default: the file read as <PATCH>/valuables_purse.txt.
		if (rest == "default") {
			Valuables_purse::set_patch_override(nullptr);
		} else {
			Valuables_purse::set_patch_override(rest == "off" ? "" : rest.c_str());
		}
		model.collect();
	} else if (cmd == "inv-expect-total") {
		// inv-expect-total LABEL N: the row of this item is the purse with N pieces; N -1: it is not a purse row.
		std::string label;
		int         want = 0;
		args >> label >> want;
		model.collect();
		const Inv_row* row = model.find(labelled(label));
		const int      got = row && row->purse ? row->total : -1;
		report(got == want, "inv purse total of " + label + " is " + std::to_string(want), std::to_string(got));
	} else if (cmd == "inv-party-count") {
		// inv-party-count SHAPE N: the party's count of a shape, as a shop's usecode asks (count_objects -357).
		int shape = 0;
		int want  = 0;
		args >> shape >> want;
		Usecode_value all(-357);
		Usecode_value sv(shape);
		Usecode_value qv(c_any_qual);
		Usecode_value fv(c_any_framenum);
		const int     got = Inv_test_usecode::count(all, sv, qv, fv).get_int_value();
		report(got == want, "inv party count of " + std::to_string(shape) + " is " + std::to_string(want), std::to_string(got));
	} else if (cmd == "inv-party-remove") {
		// inv-party-remove QTY SHAPE ok|fail: remove_party_items, as a shop's usecode pays.
		int         qty   = 0;
		int         shape = 0;
		std::string want;
		args >> qty >> shape >> want;
		Usecode_value qv(qty);
		Usecode_value sv(shape);
		Usecode_value ql(c_any_qual);
		Usecode_value fv(c_any_framenum);
		const bool    got = Inv_test_usecode::remove(qv, sv, ql, fv).get_int_value() != 0;
		report(got == (want == "ok"), "inv party remove " + rest, got ? "ok" : "fail");
		model.collect();
	} else if (cmd == "inv-give-usecode") {
		// inv-give-usecode QTY SHAPE: add_party_items, as usecode pays gold or hands out gems.
		int qty   = 0;
		int shape = 0;
		args >> qty >> shape;
		Usecode_value qv(qty);
		Usecode_value sv(shape);
		Usecode_value ql(c_any_qual);
		Usecode_value fv(c_any_framenum);
		Usecode_value tv(0);
		Inv_test_usecode::add(qv, sv, ql, fv, tv);
		model.collect();
	} else if (cmd == "inv-expect-where") {
		// inv-expect-where LABEL TEXT, TEXT as printed by where_is, e.g. "npc:2 loose", "bag:pack", "npc:1 slot:8".
		std::string label;
		args >> label;
		std::string want;
		std::getline(args, want);
		const auto b          = want.find_first_not_of(' ');
		want                  = b == std::string::npos ? std::string() : want.substr(b);
		const std::string got = where_is(labelled(label));
		// A trailing * accepts any text after it; a bare "npc:N" any place in that member's own inventory.
		bool ok = got == want;
		if (!ok && !want.empty() && want.back() == '*') {
			ok = got.compare(0, want.size() - 1, want, 0, want.size() - 1) == 0;
		} else if (!ok && want.compare(0, 4, "npc:") == 0 && want.find(' ') == std::string::npos) {
			ok = got.compare(0, want.size() + 1, want + " ") == 0;
		}
		report(ok, "inv " + label + " at " + want, got);
	} else if (cmd == "inv-expect-count") {
		expect_count(rest);
	} else if (cmd == "inv-expect-first") {
		expect_first(rest);
	} else if (cmd == "inv-gump") {
		gump_command(rest);
	} else if (cmd == "inv-pd") {
		paperdoll_command(rest);
	} else if (cmd == "inv-expect-quantity") {
		// inv-expect-quantity LABEL N
		std::string label;
		int         want = 0;
		args >> label >> want;
		Game_object* obj  = labelled(label);
		const bool   here = obj && obj->get_owner() != nullptr;
		const int    got  = here ? obj->get_quantity() : 0;
		report(got == want, "inv quantity of " + label + " is " + std::to_string(want), std::to_string(got));
	} else if (cmd == "inv-set-quality") {
		// inv-set-quality LABEL Q: set an item's quality (a scroll's text, a book's title).
		std::string label;
		int         quality = 0;
		args >> label >> quality;
		Game_object* obj = labelled(label);
		if (obj) {
			obj->set_quality(quality);
		}
		report(obj != nullptr, "inv-set-quality " + label, obj ? std::to_string(obj->get_quality()) : "no such item");
	} else {
		return false;
	}
	return true;
}
