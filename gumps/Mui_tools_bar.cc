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

#include "Mui_tools_bar.h"

#include "Configuration.h"
#include "Gump_manager.h"
#include "Mui_router.h"
#include "Mui_selftest.h"
#include "Notebook_gump.h"
#include "Spellbook_gump.h"
#include "actors.h"
#include "cheat.h"
#include "exult.h"
#include "files/U7file.h"    // IWYU pragma: keep
#include "files/databuf.h"
#include "files/utils.h"
#include "fnames.h"
#include "game.h"
#include "gameclk.h"
#include "gamewin.h"
#include "gumpinf.h"
#include "ignore_unused_variable_warning.h"
#include "items.h"
#include "keys.h"
#include "party.h"
#include "shapeid.h"
#include "spellbook.h"
#include "ucmachine.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <iostream>
#include <set>
#include <sstream>

extern bool g_waiting_for_click;

namespace {
	constexpr int bar_height = 24;
	constexpr int cell_max   = 24;
	constexpr int cell_min   = 14;
	constexpr int group_gap  = 4;

	Quick_slots g_slots;

	std::string yes_no(const char* key, const char* fallback) {
		std::string v;
		config->value(key, v, fallback);
		return v;
	}

	Game_window* window() {
		return Game_window::get_instance();
	}

	Actor* actor_of(int npc) {
		return window()->get_npc(npc);
	}

	// Every object a party member carries whose shape the predicate wants.
	template <typename Want>
	void gather(Actor* member, Want want, std::vector<Tools_item>& out) {
		Game_object_vector vec;
		member->get_objects(vec, c_any_shapenum, c_any_qual, c_any_framenum);
		for (Game_object* obj : vec) {
			if (want(obj->get_shapenum())) {
				out.push_back({obj->get_shapenum(), obj->get_framenum() & 31, obj->get_quantity(), obj});
			}
		}
	}

	// The game side of the quick slots.
	class Game_quick_world : public Quick_world {
	public:
		int count_items(int npc, int shape, int frame) override {
			Actor* a = actor_of(npc);
			return a ? a->count_objects(shape, c_any_qual, frame < 0 ? c_any_framenum : frame) : 0;
		}

		bool use_item(int npc, int shape, int frame) override {
			Actor* a = actor_of(npc);
			if (!a) {
				return false;
			}
			Game_object* obj = a->find_item(shape, c_any_qual, frame < 0 ? c_any_framenum : frame);
			if (!obj) {
				return false;
			}
			Game_window* gwin = window();
			if (!gwin->main_actor_can_act()) {
				return false;
			}
			// The same call a double-click makes. A target prompt (a potion asks who drinks it) is
			// answered with the slot's own character, then the intercept is put back.
			Usecode_machine* uc = gwin->get_usecode();
			Game_object*     oldtarg;
			Tile_coord*      oldtile;
			uc->save_intercept(oldtarg, oldtile);
			uc->init_conversation();
			uc->intercept_click_on_item(a);
			obj->activate(1);
			uc->restore_intercept(oldtarg, oldtile);
			return true;
		}

		Spellbook_object* book_of(int npc) {
			Actor* a = actor_of(npc);
			if (!a) {
				return nullptr;
			}
			Game_object_vector vec;
			a->get_objects(vec, c_any_shapenum, c_any_qual, c_any_framenum);
			for (Game_object* obj : vec) {
				if (obj->as_spellbook()) {
					return obj->as_spellbook();
				}
			}
			return nullptr;
		}

		bool has_spellbook(int npc) override {
			return book_of(npc) != nullptr;
		}

		int spell_casts(int npc, int spell) override {
			Spellbook_object* book = book_of(npc);
			Actor*            a    = actor_of(npc);
			return book && a ? book->casts_possible(a, spell) : 0;
		}

		bool cast_spell(int npc, int spell) override {
			Spellbook_object* book = book_of(npc);
			Actor*            a    = actor_of(npc);
			if (!book || !a || !book->has_spell(spell) || !window()->main_actor_can_act()) {
				return false;
			}
			// The path the spellbook's click takes: check, then cast.
			if (!book->can_do_spell(a, spell)) {
				return false;
			}
			return book->do_spell(a, spell, true, window()->in_combat());
		}
	};

	// Item names carry plural markup ("/potion//s"): keep the singular word.
	std::string clean_name(const char* raw) {
		std::string n = raw ? raw : "";
		if (!n.empty() && n[0] == '/') {
			n.erase(0, 1);
		}
		const auto slash = n.find('/');
		if (slash != std::string::npos) {
			n.erase(slash);
		}
		return n;
	}

	std::string pretty(std::string cmd) {
		std::transform(cmd.begin(), cmd.end(), cmd.begin(), [](unsigned char c) {
			return c == '_' ? ' ' : static_cast<char>(std::tolower(c));
		});
		if (!cmd.empty()) {
			cmd[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(cmd[0])));
		}
		return cmd;
	}

	void dispatch(const std::string& cmd, int activate_shape) {
		if (cmd.empty()) {
			return;
		}
		Game_window* gwin = window();
		if (cmd.compare(0, 14, "activate_item(") == 0) {
			const auto close = cmd.find(')');
			if (close != std::string::npos) {
				gwin->activate_item(std::stoi(cmd.substr(14, close - 14)));
			}
			return;
		}
		if (cmd == "activate_item") {
			if (activate_shape >= 0) {
				gwin->activate_item(activate_shape);
			}
			return;
		}
		if (auto func = GetExultAction(cmd)) {
			const int params[c_maxparams] = {-1, -1, -1, -1};
			func(params);
		}
	}
}    // namespace

Quick_slots& Mui_tools_bar::slot_store() {
	return g_slots;
}

const Quick_slots& Mui_tools_bar::quick() const {
	return g_slots;
}

Mui_tools_bar* Mui_tools_bar::get() {
	return dynamic_cast<Mui_tools_bar*>(g_shortcutBar);
}

bool Mui_tools_bar::wanted() {
	if (yes_no("config/video/toolbar/enabled", "no") != "yes") {
		return false;
	}
	const std::string style = Mui::menu_style();
	return style == "ultima" || style == "modern";
}

bool Mui_tools_bar::visible() {
	return get() && ShortcutBar_gump::Visible();
}

bool Mui_tools_bar::quick_keys_active() {
	return visible();
}

void Mui_tools_bar::sync() {
	Game_window* gwin = window();
	if (!gwin || gwin->is_in_exult_menu() || !gwin->get_main_actor()) {
		return;
	}
	const bool want = wanted();
	const bool have = get() != nullptr;
	if (want == have) {
		if (have) {
			get()->refresh();
		}
		return;
	}
	// One strip only: take the one that is on screen away, then put the other up.
	if (g_shortcutBar) {
		gwin->get_gump_man()->close_gump(g_shortcutBar);
		g_shortcutBar = nullptr;
	}
	if (want) {
		g_shortcutBar = new Mui_tools_bar();
	} else if (gwin->using_shortcutbar()) {
		g_shortcutBar = new ShortcutBar_gump(0, 0);
	}
	gwin->set_all_dirty();
}

void Mui_tools_bar::load_slots() {
	g_slots.clear_all();
	if (!U7exists(GAMEDAT_TOOLBAR)) {
		return;
	}
	try {
		auto in = U7open_in(GAMEDAT_TOOLBAR, true);
		if (in) {
			g_slots.read(*in);
		}
	} catch (const std::exception&) {
		g_slots.clear_all();
	}
	if (Mui_tools_bar* bar = get()) {
		bar->refresh();
	}
}

void Mui_tools_bar::save_slots() {
	// Written only when the bar is on and a slot was assigned: stock Exult never sees the file.
	if (!wanted() || !g_slots.any_assigned()) {
		U7remove(GAMEDAT_TOOLBAR);
		return;
	}
	auto out = U7open_out(GAMEDAT_TOOLBAR, true);
	if (out) {
		g_slots.write(*out);
	}
}

Mui_tools_bar::Mui_tools_bar() : ShortcutBar_gump(0, 0) {
	load_table();
	has_changed = true;
}

Mui_tools_bar::~Mui_tools_bar() = default;

void Mui_tools_bar::load_table() {
	Tools_table bundled;
	Tools_table patch;
	if (game) {
		const str_int_pair& resource = game->get_resource("files/toolbar_items");
		if (resource.str && *resource.str) {
			IExultDataSource in(resource.str, resource.num);
			if (in.good()) {
				std::string text;
				in.read(text, in.getAvail());
				bundled = parse_tools_table(text);
			}
		}
	}
	if (is_system_path_defined("<PATCH>") && U7exists(PATCH_TOOLBAR_ITEMS)) {
		IFileDataSource in(PATCH_TOOLBAR_ITEMS, true);
		if (in.good()) {
			std::string text;
			in.read(text, in.getAvail());
			patch = parse_tools_table(text);
		}
	}
	table = choose_tools_table(bundled, patch);
}

void Mui_tools_bar::refresh() {
	has_changed = true;
}

void Mui_tools_bar::check_for_updates(int shnum) {
	ignore_unused_variable_warning(shnum);
	// A pack changed: the TOOLS counts, the quick-slot counts and the gold readout may all move.
	has_changed = true;
}

void Mui_tools_bar::on_clock_minute() {
	// Only the watch readout shows the minute.
	if (has_watch) {
		has_changed = true;
	}
}

int Mui_tools_bar::selected_npc() const {
	Game_window* gwin = window();
	if (chosen_npc >= 0) {
		Actor* a = actor_of(chosen_npc);
		if (a && (a == gwin->get_main_actor() || a->is_in_party())) {
			return chosen_npc;
		}
	}
	Actor* cam = gwin->get_camera_actor();
	if (cam && (cam == gwin->get_main_actor() || cam->is_in_party())) {
		return cam->get_npc_num();
	}
	return gwin->get_main_actor() ? gwin->get_main_actor()->get_npc_num() : 0;
}

void Mui_tools_bar::select_member(int npc) {
	chosen_npc  = npc;
	has_changed = true;
}

void Mui_tools_bar::next_member() {
	Actor*    party[9];
	const int cnt = window()->get_party(party, 1);
	if (cnt <= 0) {
		return;
	}
	const int cur = selected_npc();
	int       at  = 0;
	for (int i = 0; i < cnt; ++i) {
		if (party[i]->get_npc_num() == cur) {
			at = i;
		}
	}
	select_member(party[(at + 1) % cnt]->get_npc_num());
}

std::vector<Slot_view> Mui_tools_bar::quick_view() {
	Game_quick_world world;
	return g_slots.view(selected_npc(), world);
}

bool Mui_tools_bar::assign_item(int slot, int shape, int frame) {
	if (slot < 0 || slot >= quick_slot_count) {
		return false;
	}
	Quick_ref ref;
	ref.kind  = Quick_ref::item;
	ref.shape = shape;
	ref.frame = frame;
	g_slots.assign(selected_npc(), slot, ref);
	has_changed = true;
	return true;
}

bool Mui_tools_bar::assign_spell(int slot, int spell) {
	if (slot < 0 || slot >= quick_slot_count || spell < 0) {
		return false;
	}
	Quick_ref ref;
	ref.kind     = Quick_ref::spell;
	ref.spell_id = spell;
	g_slots.assign(selected_npc(), slot, ref);
	has_changed = true;
	return true;
}

void Mui_tools_bar::clear_slot(int slot) {
	g_slots.clear(selected_npc(), slot);
	has_changed = true;
}

bool Mui_tools_bar::use_slot(int index) {
	if (index < 0 || index >= static_cast<int>(tools.size()) || !tools[index].carried || !tools[index].first) {
		return false;
	}
	Game_window* gwin = window();
	// Clicks reach the strip only outside usecode (handle_event), and keys are not read while usecode
	// waits for a click, so this is the same call a double-click makes, at the same moments.
	if (!gwin->main_actor_can_act()) {
		return false;
	}
	// As the inventory's Use does: the same call a double-click makes.
	gwin->get_usecode()->init_conversation();
	tools[index].first->activate(1);
	has_changed = true;
	return true;
}

bool Mui_tools_bar::use_quick(int slot) {
	Game_quick_world world;
	const bool       ok = g_slots.use(selected_npc(), slot, world);
	has_changed         = true;
	return ok;
}

unsigned char Mui_tools_bar::layer_alpha() const {
	int pct = 100;
	config->value("config/video/toolbar/opacity", pct, 100);
	pct = std::clamp(pct, 60, 100);
	return static_cast<unsigned char>(pct * 255 / 100);
}

int Mui_tools_bar::geometry_signature() const {
	Game_window* gwin = window();
	return gwin->get_game_width() * 7919 + gwin->get_game_height() * 31 + gwin->get_win()->get_start_x()
		   + gwin->get_win()->get_start_y() * 3;
}

bool Mui_tools_bar::needs_render() const {
	return repaint || render_layer < 0 || !window()->layer_is_visible(render_layer) || geometry != geometry_signature();
}

void Mui_tools_bar::render_done() {
	repaint  = false;
	geometry = geometry_signature();
}

void Mui_tools_bar::layer_rendered() {
	if (render_layer >= 0) {
		window()->layer_set_alpha(render_layer, layer_alpha());
	}
	render_done();
}

void Mui_tools_bar::update_gump() {
	if (!has_changed) {
		return;
	}
	has_changed        = false;
	const TileRect was = bar;
	rebuild();
	layout();
	repaint = true;
	// Ask for one paint of the strip (the old and the new area); nothing else repaints it.
	Game_window* gwin = window();
	if (was.w > 0) {
		gwin->add_dirty(was);
	}
	gwin->add_dirty(bar);
}

void Mui_tools_bar::rebuild() {
	Game_window* gwin = window();
	Actor*       party[9];
	const int    cnt = gwin->get_party(party, 1);
	// TOOLS: what each member carries that the table names.
	std::vector<Tools_carrier> carriers;
	for (int i = 0; i < cnt; ++i) {
		Tools_carrier c;
		c.name = party[i]->get_name();
		gather(
				party[i],
				[&](int shape) {
					return std::any_of(table.rows.begin(), table.rows.end(), [shape](const Tools_row& r) {
						return r.shape == shape;
					});
				},
				c.items);
		carriers.push_back(std::move(c));
	}
	tools = collect_tools(carriers, table);
	// Gold: the quantity of every currency shape the party carries.
	int gold = 0;
	for (int i = 0; i < cnt; ++i) {
		for (const int shape : table.currency) {
			gold += party[i]->count_objects(shape, c_any_qual, c_any_framenum);
		}
	}
	all.clear();
	has_watch = false;
	// GAME and PARTY: the shortcut bar's own table, so a mod that edited gump_info.txt keeps working.
	auto stock = [&](int slot, Part part, int position) {
		const Shortcutbar_icon_info* icon = Gump_info::get_shortcutbar_icon(slot);
		const auto*                  cmd  = Gump_info::get_shortcutbar_action(slot);
		if (!icon || !icon->normal.valid || icon->normal.shapefile_type == -1) {
			return;
		}
		Button b;
		b.part                                = part;
		b.index                               = position;
		b.action                              = cmd ? cmd->primary_cmd : "";
		const Shortcutbar_icon_entry* e       = &icon->normal;
		ShapeFile                     sf      = e->get_shapefile();
		int                           shape   = e->shape;
		int                           frame   = e->frame;
		const bool                    is_item = e->check_party_item && e->shapefile_type == 1;
		Game_object*                  have    = is_item ? is_party_item(e->shape) : nullptr;
		b.activate_shape                      = !is_item || have ? e->shape : -1;
		if (is_item && !have) {
			b.greyed = true;
			if (e->fallback_vga >= 0) {
				sf    = e->get_fallback_shapefile();
				shape = e->fallback_shape;
				frame = e->fallback_frame;
			}
		} else if (have && icon->found.valid) {
			sf    = icon->found.get_shapefile();
			shape = icon->found.shape;
			frame = icon->found.frame;
		}
		if (cmd && ((cmd->primary_cheat && !cheat()))) {
			b.greyed = true;
		}
		if (cmd && cmd->primary_cmd == "TOGGLE_COMBAT" && gwin->in_combat() && e->extra_frame >= 0) {
			frame = e->extra_frame;
		}
		// The PARTY group's inventory button wears the keyring art (the same icon in both games).
		if (part == Part::party && !table.party_icon.empty() && b.action == "INVENTORY") {
			for (const auto& t : tools) {
				if (t.id == table.party_icon) {
					sf       = SF_SHAPES_VGA;
					shape    = t.shape;
					frame    = t.frame;
					b.greyed = false;
				}
			}
		}
		b.file  = static_cast<int>(sf);
		b.shape = shape;
		b.frame = frame;
		b.label = is_item ? clean_name(get_item_name(e->shape)) : pretty(b.action);
		if (b.label.empty() || b.label == "Activate item") {
			b.label = clean_name(get_item_name(e->shape));
		}
		b.tooltip = b.label;
		all.push_back(std::move(b));
	};
	int pos = 0;
	for (const int slot : table.game_slots) {
		stock(slot, Part::game, pos++);
	}
	pos = 0;
	for (const int slot : table.party_slots) {
		stock(slot, Part::party, pos++);
	}
	// TOOLS.
	for (size_t i = 0; i < tools.size(); ++i) {
		const Tools_slot& t = tools[i];
		Button            b;
		b.part    = Part::tools;
		b.index   = static_cast<int>(i);
		b.file    = static_cast<int>(SF_SHAPES_VGA);
		b.shape   = t.shape;
		b.frame   = t.frame;
		b.greyed  = !t.carried;
		b.count   = t.count;
		b.label   = pretty(t.id);
		b.tooltip = t.carried ? b.label + " (" + t.carrier + ")" : b.label;
		if (t.carried && !t.readout.empty()) {
			char buf[48];
			if (t.readout == "time") {
				has_watch = true;
				snprintf(buf, sizeof(buf), "%d:%02d", gwin->get_clock()->get_hour(), gwin->get_clock()->get_minute());
			} else if (t.readout == "gold") {
				snprintf(buf, sizeof(buf), "%d", gold);
			} else {
				const Tile_coord at = gwin->get_main_actor()->get_tile();
				snprintf(buf, sizeof(buf), "%d,%d", at.tx, at.ty);
			}
			b.readout = buf;
		}
		all.push_back(std::move(b));
	}
	// QUICK: whose slots they are (click: the next party member), then that character's eight slots.
	Game_quick_world world;
	const int        npc = selected_npc();
	{
		Button who;
		who.part  = Part::quick;
		who.index = -1;
		who.shape = -1;
		Actor* a  = actor_of(npc);
		who.label = a ? a->get_name() : "";
		who.readout.clear();
		who.key     = who.label.substr(0, 3);
		who.tooltip = who.label;
		all.push_back(std::move(who));
	}
	for (int s = 0; s < quick_slot_count; ++s) {
		const Slot_view v = g_slots.view_slot(npc, s, world);
		Button          b;
		b.part   = Part::quick;
		b.index  = s;
		b.key    = std::to_string(s + 1);
		b.count  = v.count;
		b.greyed = v.ref.kind != Quick_ref::empty && !v.usable;
		if (v.ref.kind == Quick_ref::item) {
			b.file  = static_cast<int>(SF_SHAPES_VGA);
			b.shape = v.ref.shape;
			b.frame = v.ref.frame < 0 ? 0 : v.ref.frame;
			b.label = clean_name(get_item_name(v.ref.shape));
		} else if (v.ref.kind == Quick_ref::spell) {
			const ShapeID icon = Spellbook_gump::spell_icon(v.ref.spell_id);
			b.file             = static_cast<int>(SF_GUMPS_VGA);
			b.shape            = icon.get_shapenum();
			b.frame            = icon.get_framenum();
			b.label            = "Spell " + std::to_string(v.ref.spell_id);
		} else {
			b.shape = -1;
		}
		b.tooltip = b.label.empty() ? "Quick slot " + b.key
									: b.label + " [" + b.key + "]" + (v.reason.empty() ? "" : " (" + v.reason + ")");
		all.push_back(std::move(b));
	}
	if (focus >= static_cast<int>(all.size())) {
		focus = -1;
	}
}

void Mui_tools_bar::layout() {
	Game_window*   gwin = window();
	Shape_manager* sman = Shape_manager::get_instance();
	const int      sx   = gwin->get_win()->get_start_x();
	const int      sy   = gwin->get_win()->get_start_y();
	const int      gw   = gwin->get_game_width();
	const int      gh   = gwin->get_game_height();
	startx              = sx;
	starty              = sy;
	gamex               = gw;
	gamey               = gh;
	resx                = gwin->get_win()->get_full_width();
	resy                = gwin->get_win()->get_full_height();
	// How wide is everything at a cell size?
	auto total_at = [&](int cell, bool readouts) {
		int  w     = 2;
		Part prev  = Part::game;
		bool first = true;
		for (const auto& b : all) {
			if (!first && b.part != prev) {
				w += group_gap;
			}
			first = false;
			prev  = b.part;
			w += cell;
			if (readouts && !b.readout.empty()) {
				w += sman->get_text_width(2, b.readout.c_str()) + 3;
			}
		}
		return w + 2;
	};
	int  cell     = cell_max;
	bool readouts = true;
	while (cell > cell_min && total_at(cell, readouts) > gw) {
		--cell;
	}
	if (total_at(cell, readouts) > gw) {
		readouts = false;
	}
	const int total = total_at(cell, readouts);
	int       x     = sx + std::max(0, (gw - total) / 2) + 2;
	const int y     = sy + gh - bar_height;
	bar             = TileRect(x - 2, y, total, bar_height);
	Part prev       = Part::game;
	bool first      = true;
	for (auto& b : all) {
		if (!first && b.part != prev) {
			x += group_gap;
		}
		first = false;
		prev  = b.part;
		int w = cell;
		if (!readouts) {
			b.readout.clear();
		}
		b.rect = TileRect(x, y, w, bar_height);
		x += w;
		if (!b.readout.empty()) {
			x += sman->get_text_width(2, b.readout.c_str()) + 3;
		}
	}
}

TileRect Mui_tools_bar::get_rect() const {
	return bar.w > 0 ? bar : TileRect(startx, starty + gamey - bar_height, 320, bar_height);
}

bool Mui_tools_bar::has_point(int x, int y) const {
	return get_rect().has_point(x, y);
}

int Mui_tools_bar::hit(int gx, int gy) const {
	for (size_t i = 0; i < all.size(); ++i) {
		if (all[i].rect.has_point(gx, gy)) {
			return static_cast<int>(i);
		}
	}
	return -1;
}

int Mui_tools_bar::slot_at(int gx, int gy) const {
	const int i = hit(gx, gy);
	return i >= 0 && all[i].part == Part::quick && all[i].index >= 0 ? all[i].index : -1;
}

void Mui_tools_bar::paint() {
	Game_window*   gwin = window();
	Shape_manager* sman = Shape_manager::get_instance();
	++paints;
	const unsigned char panel = Shape_manager::get_special_pixel(BLACK_PIXEL);
	{
		int px = bar.x;
		int py = bar.y;
		local_to_screen(px, py);
		gwin->get_win()->fill8(panel, bar.w, bar.h, px, py);
	}
	for (size_t i = 0; i < all.size(); ++i) {
		const Button& b = all[i];
		if (b.shape >= 0) {
			ShapeID      id(b.shape, b.frame, static_cast<ShapeFile>(b.file));
			Shape_frame* fr = id.get_shape();
			if (fr) {
				int ix = b.rect.x + (b.rect.w - fr->get_width()) / 2 + fr->get_xleft();
				int iy = b.rect.y + (bar_height - fr->get_height()) / 2 + fr->get_yabove();
				local_to_screen(ix, iy);
				// Art larger than its cell (a spell's scroll) is clipped to the cell.
				int cx = b.rect.x;
				int cy = b.rect.y;
				local_to_screen(cx, cy);
				gwin->get_win()->set_clip(cx, cy, b.rect.w, b.rect.h);
				sman->paint_shape(ix, iy, fr);
				gwin->get_win()->clear_clip();
				if (b.greyed) {
					// Dim it: the panel colour over every other pixel.
					int ox = b.rect.x;
					int oy = b.rect.y;
					local_to_screen(ox, oy);
					for (int yy = 0; yy < b.rect.h; ++yy) {
						for (int xx = (yy & 1); xx < b.rect.w; xx += 2) {
							gwin->get_win()->fill8(panel, 1, 1, ox + xx, oy + yy);
						}
					}
				}
			}
		}
		// Slot number, and a count when there is more than one.
		if (b.part == Part::quick) {
			int tx = b.rect.x + 1;
			int ty = b.rect.y + 1;
			local_to_screen(tx, ty);
			sman->paint_text(2, b.key.c_str(), tx, ty);
		}
		if (b.count > 1 && b.shape >= 0) {
			const std::string n  = std::to_string(b.count);
			int               tx = b.rect.x + b.rect.w - sman->get_text_width(2, n.c_str()) - 1;
			int               ty = b.rect.y + bar_height - sman->get_text_height(2) - 1;
			local_to_screen(tx, ty);
			sman->paint_text(2, n.c_str(), tx, ty);
		}
		if (!b.readout.empty()) {
			int tx = b.rect.x + b.rect.w + 1;
			int ty = b.rect.y + (bar_height - sman->get_text_height(2)) / 2;
			local_to_screen(tx, ty);
			sman->paint_text(2, b.readout.c_str(), tx, ty);
		}
		if (static_cast<int>(i) == focus) {
			const unsigned char ring = Shape_manager::get_special_pixel(HIT_PIXEL);
			int                 fx   = b.rect.x;
			int                 fy   = b.rect.y;
			local_to_screen(fx, fy);
			gwin->get_win()->fill8(ring, b.rect.w, 1, fx, fy);
			gwin->get_win()->fill8(ring, b.rect.w, 1, fx, fy + b.rect.h - 1);
			gwin->get_win()->fill8(ring, 1, b.rect.h, fx, fy);
			gwin->get_win()->fill8(ring, 1, b.rect.h, fx + b.rect.w - 1, fy);
		}
	}
	gwin->set_painted();
}

bool Mui_tools_bar::click_button(int index) {
	if (index < 0 || index >= static_cast<int>(all.size())) {
		return false;
	}
	const Button b = all[index];
	switch (b.part) {
	case Part::tools:
		return use_slot(b.index);
	case Part::quick:
		if (b.index < 0) {
			next_member();
			return true;
		}
		return use_quick(b.index);
	default:
		if (b.greyed) {
			return false;
		}
		dispatch(b.action, b.activate_shape);
		has_changed = true;
		return true;
	}
}

void Mui_tools_bar::focus_move(int delta) {
	if (all.empty()) {
		focus = -1;
		return;
	}
	const int n = static_cast<int>(all.size());
	focus       = focus < 0 ? (delta > 0 ? 0 : n - 1) : ((focus + delta) % n + n) % n;
	repaint     = true;
	window()->add_dirty(bar);
}

bool Mui_tools_bar::activate_focus() {
	return click_button(focus);
}

std::string Mui_tools_bar::describe_button(int index) const {
	if (index < 0 || index >= static_cast<int>(all.size())) {
		return "";
	}
	static const char* names[] = {"game", "party", "tools", "quick"};
	const Button&      b       = all[index];
	std::ostringstream out;
	out << names[static_cast<int>(b.part)] << ' ' << b.index << " label=\"" << b.label << "\" count=" << b.count
		<< " greyed=" << (b.greyed ? "yes" : "no") << " readout=\"" << b.readout << "\" key=" << b.key << " w=" << b.rect.w
		<< " h=" << b.rect.h;
	if (b.part == Part::tools && b.index < static_cast<int>(tools.size())) {
		out << " carrier=\"" << tools[b.index].carrier << '"';
	}
	return out.str();
}

int Mui_tools_bar::handle_event(SDL_Event* event) {
	if (event->type != SDL_EVENT_MOUSE_BUTTON_DOWN && event->type != SDL_EVENT_MOUSE_BUTTON_UP) {
		return 0;
	}
	Game_window* gwin = window();
	if (gumpman->modal_gump_mode() || gwin->get_usecode()->in_usecode() || g_waiting_for_click || Notebook_gump::get_instance()) {
		return 0;
	}
	int x;
	int y;
	gwin->get_win()->screen_to_game(event->button.x, event->button.y, gwin->get_fastmouse(), x, y);
	Gump* on_gump = gumpman->find_gump(x, y);
	int   barx    = x;
	int   bary    = y;
	if (render_layer >= 0 && gwin->layer_is_visible(render_layer)) {
		gumpman->map_game_to_gump(this, x, y, barx, bary);
	}
	if (!bar.has_point(barx, bary)) {
		pressed = -1;
		return 0;
	}
	if (on_gump && on_gump != this) {
		return 0;    // Do not click through a window.
	}
	const int i = hit(barx, bary);
	if (event->type == SDL_EVENT_MOUSE_BUTTON_DOWN) {
		pressed = event->button.button == SDL_BUTTON_LEFT ? i : -1;
		if (event->button.button == SDL_BUTTON_RIGHT && i >= 0 && all[i].part == Part::quick && all[i].index >= 0) {
			clear_slot(all[i].index);
		}
		return 1;
	}
	if (event->button.button == SDL_BUTTON_LEFT && i >= 0 && i == pressed) {
		click_button(i);
	}
	pressed = -1;
	return 1;
}

// ---- headless test commands ------------------------------------------------------------------

bool Mui_tools_bar::run_command(const std::string& cmd, const std::string& rest) {
	if (cmd != "toolsbar") {
		return false;
	}
	std::istringstream args(rest);
	std::string        sub;
	args >> sub;
	auto report = [&](bool ok, const std::string& what, const std::string& got) {
		Mui_selftest::report(ok, "toolsbar " + what, got);
	};
	Mui_tools_bar* bar = get();
	if (sub == "expect-present") {
		std::string want;
		args >> want;
		report((bar != nullptr) == (want == "yes"), rest, bar ? "present" : "absent");
		return true;
	}
	if (sub == "expect-stock") {
		// The stock shortcut bar, and not the Tools bar, is the one on screen.
		std::string want;
		args >> want;
		const bool stock = g_shortcutBar && !bar;
		report(stock == (want == "yes"), rest, stock ? "stock bar" : bar ? "tools bar" : "none");
		return true;
	}
	if (sub == "stock") {
		// stock on|off: the shortcut bar option (a test helper; the Tools bar replaces it while it is wanted).
		std::string onoff;
		args >> onoff;
		window()->set_shortcutbar(onoff == "on" ? 1 : 0);
		return true;
	}
	if (sub == "expect-saved") {
		// expect-saved yes|no: <GAMEDAT>/toolbar.dat exists.
		std::string want;
		args >> want;
		const bool have = U7exists(GAMEDAT_TOOLBAR);
		report(have == (want == "yes"), rest, have ? "yes" : "no");
		return true;
	}
	if (sub == "sync") {
		sync();
		return true;
	}
	if (!bar) {
		report(false, rest, "no Tools bar");
		return true;
	}
	if (sub == "update") {
		bar->has_changed = true;
		bar->update_gump();
	} else if (sub == "dump") {
		bar->update_gump();
		std::cout << "MUI-TEST info toolsbar npc " << bar->selected_npc() << " at " << bar->bar.x << ',' << bar->bar.y << ' '
				  << bar->bar.w << 'x' << bar->bar.h << " alpha " << static_cast<int>(bar->layer_alpha()) << std::endl;
		for (size_t i = 0; i < bar->all.size(); ++i) {
			std::cout << "MUI-TEST info toolsbar " << i << ' ' << bar->describe_button(static_cast<int>(i)) << std::endl;
		}
		Game_quick_world world;
		const auto       view = g_slots.view(bar->selected_npc(), world);
		for (size_t i = 0; i < view.size(); ++i) {
			std::cout << "MUI-TEST info toolsbar quick npc=" << bar->selected_npc() << " slot=" << i + 1
					  << " kind=" << view[i].ref.kind << " shape=" << view[i].ref.shape << " spell=" << view[i].ref.spell_id
					  << " count=" << view[i].count << " usable=" << (view[i].usable ? "yes" : "no") << " reason=\""
					  << view[i].reason << '"' << std::endl;
		}
	} else if (sub == "expect-tool") {
		// expect-tool ID carried|missing [COUNT]
		std::string id;
		std::string state;
		int         count = -1;
		args >> id >> state >> count;
		bar->update_gump();
		const Tools_slot* found = nullptr;
		for (const auto& t : bar->tools) {
			if (t.id == id) {
				found = &t;
			}
		}
		const bool ok = found && found->carried == (state == "carried") && (count < 0 || found->count == count);
		report(ok, rest,
			   found ? (found->carried ? "carried x" + std::to_string(found->count) : std::string("missing")) : "no such tool");
	} else if (sub == "expect-readout") {
		// expect-readout ID none|any|TEXT
		std::string id;
		std::string want;
		args >> id >> want;
		bar->update_gump();
		std::string got = "no such tool";
		for (const auto& b : bar->all) {
			if (b.part == Part::tools && b.index < static_cast<int>(bar->tools.size()) && bar->tools[b.index].id == id) {
				got = b.readout;
			}
		}
		const bool ok = want == "none" ? got.empty() : want == "any" ? !got.empty() && got != "no such tool" : got == want;
		report(ok, rest, got.empty() ? "none" : got);
	} else if (sub == "use-tool") {
		std::string id;
		args >> id;
		bar->update_gump();
		bool used = false;
		for (size_t i = 0; i < bar->tools.size(); ++i) {
			if (bar->tools[i].id == id) {
				used = bar->use_slot(static_cast<int>(i));
			}
		}
		report(used, rest, used ? "used" : "not used");
	} else if (sub == "use-quick") {
		// use-quick N [refused]
		int         n = 0;
		std::string how;
		args >> n >> how;
		const bool ok = bar->use_quick(n - 1);
		report(ok == (how != "refused"), rest, ok ? "used" : "not used");
	} else if (sub == "assign") {
		// assign N item SHAPE FRAME | assign N spell NUMBER
		int         n = 0;
		std::string kind;
		int         a = 0;
		int         b = -1;
		args >> n >> kind >> a >> b;
		const bool ok = kind == "item" ? bar->assign_item(n - 1, a, b) : bar->assign_spell(n - 1, a);
		report(ok, rest, ok ? "assigned" : "refused");
	} else if (sub == "clear-all") {
		// Every character's slots (the scratch gamedat keeps the last run's toolbar.dat).
		g_slots.clear_all();
		bar->refresh();
	} else if (sub == "clear") {
		int n = 0;
		args >> n;
		bar->clear_slot(n - 1);
	} else if (sub == "expect-slot") {
		// expect-slot N empty | item SHAPE | spell NUMBER, then optional "count C" and "usable yes|no"
		int         n = 0;
		std::string kind;
		args >> n >> kind;
		bar->update_gump();
		Game_quick_world world;
		const Slot_view  v  = g_slots.view_slot(bar->selected_npc(), n - 1, world);
		bool             ok = kind == "empty" ? v.ref.kind == Quick_ref::empty : false;
		if (kind == "item" || kind == "spell") {
			int number = 0;
			args >> number;
			ok = kind == "item" ? v.ref.kind == Quick_ref::item && v.ref.shape == number
								: v.ref.kind == Quick_ref::spell && v.ref.spell_id == number;
		}
		std::string word;
		while (args >> word) {
			if (word == "count") {
				int c = 0;
				args >> c;
				ok = ok && v.count == c;
			} else if (word == "usable") {
				std::string yn;
				args >> yn;
				ok = ok && v.usable == (yn == "yes");
			}
		}
		report(ok, rest,
			   "kind=" + std::to_string(v.ref.kind) + " count=" + std::to_string(v.count) + (v.usable ? " usable" : " not usable")
					   + " " + v.reason);
	} else if (sub == "select") {
		int npc = -1;
		args >> npc;
		bar->select_member(npc);
		bar->update_gump();
	} else if (sub == "next-member") {
		bar->next_member();
		bar->update_gump();
	} else if (sub == "expect-selected") {
		int npc = -1;
		args >> npc;
		report(bar->selected_npc() == npc, rest, std::to_string(bar->selected_npc()));
	} else if (sub == "focus") {
		std::string what;
		args >> what;
		if (what == "next") {
			bar->focus_move(1);
		} else if (what == "prev") {
			bar->focus_move(-1);
		} else if (what == "activate") {
			const bool ok = bar->activate_focus();
			report(ok, rest, ok ? "activated" : "nothing to activate");
		} else if (what == "expect-walk") {
			// Every button is reached by moving focus alone, and the walk comes back to its start.
			bar->update_gump();
			bar->focus = -1;
			std::set<int> seen;
			for (size_t i = 0; i < bar->all.size(); ++i) {
				bar->focus_move(1);
				seen.insert(bar->focus);
			}
			report(seen.size() == bar->all.size() && !seen.empty(), rest,
				   std::to_string(seen.size()) + " of " + std::to_string(bar->all.size()));
		}
	} else if (sub == "paints") {
		std::string what;
		args >> what;
		static int stored = 0;
		if (what == "store") {
			stored = bar->paints;
		} else if (what == "expect-same") {
			report(bar->paints == stored, rest, std::to_string(bar->paints - stored) + " repaints");
		} else if (what == "expect-more") {
			report(bar->paints > stored, rest, std::to_string(bar->paints - stored) + " repaints");
		}
	} else if (sub == "expect-min-hit") {
		int min = 0;
		args >> min;
		bar->update_gump();
		bool ok = !bar->all.empty();
		for (const auto& b : bar->all) {
			ok = ok && b.rect.w >= min && b.rect.h >= min;
		}
		report(ok, rest, std::to_string(bar->all.empty() ? 0 : bar->all[0].rect.w) + " wide");
	} else if (sub == "expect-alpha") {
		int pct = 0;
		args >> pct;
		report(bar->layer_alpha() == static_cast<unsigned char>(pct * 255 / 100), rest, std::to_string(bar->layer_alpha()));
	} else if (sub == "key") {
		// key N: press and release the plain digit N through the key bindings, as the main loop does.
		int n = 0;
		args >> n;
		SDL_Event ev;
		SDL_zero(ev);
		ev.type            = SDL_EVENT_KEY_DOWN;
		ev.key.key         = static_cast<SDL_Keycode>(SDLK_0 + n);
		ev.key.mod         = SDL_KMOD_NONE;
		const bool handled = keybinder->HandleEvent(ev);
		ev.type            = SDL_EVENT_KEY_UP;
		keybinder->HandleEvent(ev);
		report(handled, rest, handled ? "handled" : "not bound");
	} else if (sub == "bind-player") {
		// bind-player LINE: a keys-file line as the player's own (bind-player reset: the configured set again).
		std::string line;
		std::getline(args, line);
		const auto lb = line.find_first_not_of(' ');
		line          = lb == std::string::npos ? std::string() : line.substr(lb);
		if (line == "reset") {
			keybinder->Flush();
			keybinder->LoadConfigured();
		} else {
			keybinder->LoadFromText(line + "\n", KeyBinder::Source::file);
		}
	} else if (sub == "paint") {
		// One paint of the world and its gumps, as the main loop makes when something is dirty.
		window()->set_all_dirty();
		window()->paint();
	} else if (sub == "expect-dirty") {
		// expect-dirty yes|no: whether the next paint redraws the strip.
		std::string want;
		args >> want;
		const bool dirty = bar->has_changed || bar->needs_render();
		report(dirty == (want == "yes"), rest, dirty ? "yes" : "no");
	} else if (sub == "cheats") {
		// cheats on|off: the game's cheat switch (a test helper).
		std::string onoff;
		args >> onoff;
		cheat.set_enabled(onoff == "on");
		bar->refresh();
	} else if (sub == "expect-cell") {
		// expect-cell game|party N greyed|normal
		std::string part;
		int         n = 0;
		std::string want;
		args >> part >> n >> want;
		bar->update_gump();
		const Part  p   = part == "game" ? Part::game : Part::party;
		std::string got = "no such cell";
		for (const auto& b : bar->all) {
			if (b.part == p && b.index == n) {
				got = b.greyed ? "greyed" : "normal";
			}
		}
		report(got == want, rest, got);
	} else if (sub == "expect-idle") {
		// No usecode is running (a test waits for this before using a slot).
		const bool busy = window()->get_usecode()->in_usecode();
		report(!busy, rest, busy ? "usecode running" : "idle");
	} else if (sub == "expect-npc-flag") {
		// expect-npc-flag NPC FLAG on|off
		int         npc = -1;
		int         flg = 0;
		std::string onoff;
		args >> npc >> flg >> onoff;
		Actor*     a  = actor_of(npc);
		const bool on = a && a->get_flag(flg);
		report(a && on == (onoff == "on"), rest, !a ? "no such NPC" : on ? "on" : "off");
	} else if (sub == "expect-bottom") {
		// The strip sits on the bottom edge of the game area.
		bar->update_gump();
		const Game_window* gwin = window();
		const int          edge = gwin->get_win()->get_start_y() + gwin->get_game_height();
		report(bar->bar.y + bar->bar.h == edge, rest, std::to_string(bar->bar.y + bar->bar.h) + " vs " + std::to_string(edge));
	} else {
		report(false, rest, "unknown toolsbar command");
	}
	return true;
}
