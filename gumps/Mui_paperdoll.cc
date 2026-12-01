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
#include "Mui_paperdoll.h"

#include "Configuration.h"
#include "Controller.h"
#include "Gump_button.h"
#include "Gump_manager.h"
#include "Gump_skin.h"
#include "Mui_painter.h"
#include "Mui_router.h"
#include "Mui_window.h"
#include "Pad_logic.h"
#include "Valuables_purse.h"
#include "actors.h"
#include "contain.h"
#include "gamewin.h"
#include "gumpinf.h"
#include "imagewin.h"
#include "misc_buttons.h"
#include "mouse.h"
#include "ready.h"
#include "shapeid.h"

#include <algorithm>
#include <cmath>
#include <set>
#include <string>

namespace {
	constexpr int slot_spots = 17;    // Head to gloves; the usecode container has no tile.
	constexpr int pad        = 4;     // Game pixels round the tile grid.
	constexpr int grid_cols  = 4;     // The tile grid is this wide (see paperdoll_slot, set 4).

	const char* const spot_names[slot_spots]
			= {"Head",  "Back", "Belt", "Left hand",         "Left finger",   "Legs", "Feet",  "Right finger", "Right hand",
			   "Torso", "Neck", "Ammo", "Back (two-handed)", "Back (shield)", "Ears", "Cloak", "Gloves"};

	const char* const mode_names[10]
			= {"Nearest", "Weakest", "Strongest", "Berserk", "Protect", "Defend", "Flank", "Flee", "Random", "Manual"};

	// The stock rule of Paperdoll_gump::find_closest: which spot holds an item that fills several.
	int Alias_spot(const Actor* npc, int spot) {
		if ((spot == back_shield || spot == back_2h) && npc->is_scabbard_used()) {
			return belt;
		}
		if (spot == cloak && npc->is_neck_used()) {
			return amulet;
		}
		if (spot == rhand && npc->is_two_handed()) {
			return lhand;
		}
		if ((spot == rfinger || spot == gloves) && npc->is_two_fingered()) {
			return lfinger;
		}
		return spot;
	}

	std::string Msg(int id, const char* english) {
		return Mui_window::message_or(id, english);
	}
}    // namespace

bool Mui_paperdoll::wanted() {
	std::string style;
	config->value("config/gameplay/paperdoll/style", style, "classic");
	return style == "themed" && Gump_theme::current() != nullptr;
}

Mui_paperdoll::Mui_paperdoll(Container_game_object* cont, int initx, int inity, int shnum)
		: Paperdoll_gump(cont, initx, inity, shnum) {
	repose_items();
}

Mui_paperdoll::~Mui_paperdoll() = default;

int Mui_paperdoll::alias_spot(int spot) const {
	return Alias_spot(container->as_actor(), spot);
}

// Items on the doll are placed where the doll shows them (Paperdoll_gump::set_to_spot).
void Mui_paperdoll::repose_items() {
	for (int i = 0; i < 18; i++) {
		if (Game_object* obj = container->get_readied(i)) {
			set_to_spot(obj, i);
		}
	}
}

/*
 *  The tile grid. The stock spots come from the paperdoll_slot rows (set 4);
 *  the extra ring tiles follow in the first free cells after the last stock
 *  row's tiles, left to right, wrapping to a new row when a row is full.
 */
std::vector<Mui_paperdoll::Tile> Mui_paperdoll::layout() const {
	std::vector<Tile> all;
	Shape_frame*      art = get_shape();
	Actor*            npc = container ? container->as_actor() : nullptr;
	if (!art || !npc || Gump_theme::current() == nullptr) {
		return all;
	}
	std::set<std::pair<int, int>> used;
	int                           last_row = -1;
	for (int spot = 0; spot < slot_spots; spot++) {
		const Paperdoll_slot_info* info = Gump_info::get_paperdoll_slot(spot);
		if (!info || !info->pos[Paperdoll_slot_info::set_cell].valid) {
			continue;
		}
		Tile t;
		t.spot = spot;
		t.col  = std::clamp(info->pos[Paperdoll_slot_info::set_cell].x, 0, grid_cols - 1);
		t.row  = std::max(0, info->pos[Paperdoll_slot_info::set_cell].y);
		if (!used.insert({t.col, t.row}).second) {
			continue;    // Two spots on one cell: the first wins.
		}
		last_row = std::max(last_row, t.row);
		all.push_back(t);
	}
	// Extra ring tiles.
	int col = 0;
	int row = std::max(0, last_row);
	for (int i = 0; i < npc->extra_ring_count(); i++) {
		while (used.count({col, row}) != 0) {
			if (++col >= grid_cols) {
				col = 0;
				row++;
			}
		}
		Tile t;
		t.ring = i;
		t.col  = col;
		t.row  = row;
		used.insert({col, row});
		all.push_back(t);
	}
	int rows = 1;
	for (const Tile& t : all) {
		rows = std::max(rows, t.row + 1);
	}
	// The panel stands right of the art and is as tall as the art: the tiles' size follows the rows.
	const int left  = x - art->get_xleft() + art->get_width() + pad;
	const int top   = y - art->get_yabove();
	const int pitch = std::clamp((art->get_height() - pad) / rows, 8, 26);
	for (Tile& t : all) {
		t.rect = TileRect(left + t.col * pitch, top + pad / 2 + t.row * pitch, pitch, pitch);
	}
	return all;
}

std::vector<Mui_paperdoll::Tile> Mui_paperdoll::tiles() const {
	return layout();
}

// The tile panel right of the art.
TileRect Mui_paperdoll::side_rect() const {
	Shape_frame*            art = get_shape();
	const std::vector<Tile> all = layout();
	if (!art || all.empty()) {
		return TileRect(0, 0, 0, 0);
	}
	const int pitch = all[0].rect.h;
	return TileRect(x - art->get_xleft() + art->get_width(), y - art->get_yabove(), grid_cols * pitch + 2 * pad, art->get_height());
}

// The stats strip under the art and the panel.
TileRect Mui_paperdoll::strip_rect() const {
	const TileRect side = side_rect();
	Shape_frame*   art  = get_shape();
	if (side.w == 0 || !art) {
		return TileRect(0, 0, 0, 0);
	}
	return TileRect(x - art->get_xleft(), side.y + side.h, art->get_width() + side.w, strip_h_ + 2);
}

// Everything the panel adds to the gump (its bounding box).
TileRect Mui_paperdoll::band_rect() const {
	const TileRect side = side_rect();
	return side.w > 0 ? side.add(strip_rect()) : side;
}

TileRect Mui_paperdoll::get_rect() const {
	TileRect       r = Paperdoll_gump::get_rect();
	const TileRect b = band_rect();
	return b.w > 0 ? r.add(b) : r;
}

bool Mui_paperdoll::has_point(int sx, int sy) const {
	return Paperdoll_gump::has_point(sx, sy) || side_rect().has_point(sx, sy) || strip_rect().has_point(sx, sy);
}

TileRect Mui_paperdoll::get_dirty() {
	TileRect r = Paperdoll_gump::get_dirty();
	return r.add(get_rect());
}

const Mui_paperdoll::Tile* Mui_paperdoll::tile_at(const std::vector<Tile>& all, int mx, int my) const {
	for (const Tile& t : all) {
		if (t.rect.has_point(mx, my)) {
			return &t;
		}
	}
	return nullptr;
}

std::string Mui_paperdoll::tile_id(const Tile& tile) const {
	return tile.ring >= 0 ? "ring" + std::to_string(tile.ring) : "spot" + std::to_string(tile.spot);
}

std::string Mui_paperdoll::tile_label(const Tile& tile) const {
	if (tile.ring >= 0) {
		return Msg(0xF22, "Ring") + " " + std::to_string(tile.ring + 3);
	}
	if (tile.spot >= 0 && tile.spot < slot_spots) {
		return Msg(0xF10 + tile.spot, spot_names[tile.spot]);
	}
	return std::string();
}

Game_object* Mui_paperdoll::tile_item(const Tile& tile) const {
	Actor* npc = container->as_actor();
	if (tile.ring >= 0) {
		return npc->extra_ring(tile.ring);
	}
	return container->get_readied(Alias_spot(npc, tile.spot));
}

bool Mui_paperdoll::tile_empty(const Tile& tile) const {
	return tile_item(tile) == nullptr;
}

std::string Mui_paperdoll::stats_text() const {
	Actor*      npc = container->as_actor();
	std::string out;
	for (const int field : Gump_info::get_paperdoll_stats_fields()) {
		std::string part;
		switch (field) {
		case 0:
			part = Msg(0xF23, "Armour") + " " + std::to_string(npc->get_armor_points());
			break;
		case 1:
			part = Msg(0xF24, "Weight") + " " + std::to_string(npc->get_weight() / 10) + "/"
				   + std::to_string(npc->get_max_weight());
			break;
		case 2:
			part = Msg(0xF25, "Strength") + " " + std::to_string(npc->get_effective_prop(Actor::strength));
			break;
		case 3: {
			const int mode = std::clamp(static_cast<int>(npc->get_attack_mode()), 0, 9);
			part           = Msg(0xF26, "Mode") + " " + Msg(0xF28 + mode, mode_names[mode]);
			break;
		}
		default:
			break;
		}
		out += (out.empty() ? "" : "   ") + part;
	}
	return out;
}

/*
 *  Picking up: the item of a tile (the tile's centre stands in for where the doll draws it). An
 *  empty tile, or one that only shows what another spot holds, finds nothing; the press still
 *  names the tile in the strip.
 */
Game_object* Mui_paperdoll::find_object(int mx, int my) {
	const std::vector<Tile> all = layout();
	if (const Tile* t = tile_at(all, mx, my)) {
		focus_id_ = tile_id(*t);
		if (t->spot >= 0 && Alias_spot(container->as_actor(), t->spot) != t->spot) {
			return nullptr;
		}
		Game_object* obj = tile_item(*t);
		if (obj) {
			Shape_frame* s = obj->get_shape();
			if (s) {
				// Where the dragged picture is held: the tile's centre.
				obj->set_shape_pos(
						t->rect.x + t->rect.w / 2 - x - object_area.x - s->get_width() / 2 + s->get_xleft(),
						t->rect.y + t->rect.h / 2 - y - object_area.y - s->get_height() / 2 + s->get_yabove());
			}
		}
		return obj;
	}
	return Paperdoll_gump::find_object(mx, my);
}

// An item taken out (a drag starts): a ring leaves its extra slot, whatever the drag ends in.
void Mui_paperdoll::remove(Game_object* obj) {
	container->as_actor()->untag_extra_ring(obj);
	Paperdoll_gump::remove(obj);
}

TileRect Mui_paperdoll::get_shape_rect(const Game_object* obj) const {
	return Gump::get_shape_rect(obj);
}

void Mui_paperdoll::get_shape_location(const Game_object* obj, int& ox, int& oy) const {
	Gump::get_shape_location(obj, ox, oy);
}

// The closest tile that is free and takes the item; -1 if none.
int Mui_paperdoll::nearest_empty(const std::vector<Tile>& all, int mx, int my, Game_object* obj) const {
	Actor* npc  = container->as_actor();
	int    best = -1;
	long   bd   = 0;
	for (size_t i = 0; i < all.size(); i++) {
		const Tile& t = all[i];
		if (!tile_empty(t)) {
			continue;
		}
		if (t.ring >= 0 ? !npc->can_wear_extra_ring(obj, t.ring) : !npc->fits_in_spot(obj, alias_spot(t.spot))) {
			continue;    // Not a ring or one the extra slots refuse; an item the spot does not take.
		}
		const long dx = mx - (t.rect.x + t.rect.w / 2);
		const long dy = my - (t.rect.y + t.rect.h / 2);
		const long d  = dx * dx + dy * dy;
		if (best < 0 || d < bd) {
			best = static_cast<int>(i);
			bd   = d;
		}
	}
	return best;
}

// Put an item in the pack (the backpack, else loose in the character), never on a free finger or hand.
bool Mui_paperdoll::put_in_pack(Game_object* obj, bool combine) {
	if (Game_object* pack = container->get_readied(backpack)) {
		if (pack->add(obj, false, combine)) {
			return true;
		}
	}
	return container->Container_game_object::add(obj, false, combine);
}

bool Mui_paperdoll::drop_on_tile(const Tile& tile, Game_object* obj, bool combine) {
	Actor* npc = container->as_actor();
	if (tile.ring >= 0) {
		if (!npc->can_wear_extra_ring(obj, tile.ring) || !put_in_pack(obj, combine)) {
			return false;
		}
		if (!npc->wear_extra_ring(obj, tile.ring)) {
			// It cannot be tagged (e.g. combined away): leave it in the pack.
			return true;
		}
		return true;
	}
	return container->add_readied(obj, tile.spot);
}

/*
 *  Drop an item. On the doll it is Paperdoll_gump::add; on the equipment panel it goes to a
 *  container under it, else to the closest free tile that takes it (two-handed, two-fingered and
 *  the other fit rules are add_readied's), else into the pack, else it is refused.
 */
bool Mui_paperdoll::add(Game_object* obj, int mx, int my, int sx, int sy, bool dont_check, bool combine) {
	const std::vector<Tile> all = layout();
	if (all.empty() || !(side_rect().has_point(mx, my) || strip_rect().has_point(mx, my))) {
		return Paperdoll_gump::add(obj, mx, my, sx, sy, dont_check, combine);
	}
	do {
		const Tile*  at   = tile_at(all, mx, my);
		Game_object* cont = at && !(at->spot >= 0 && alias_spot(at->spot) != at->spot) ? tile_item(*at) : nullptr;
		if (cont && cont->add(obj, false, combine)) {    // A bag or a stack in the tile.
			break;
		}
		const int i = nearest_empty(all, mx, my, obj);
		if (i >= 0 && drop_on_tile(all[size_t(i)], obj, combine)) {
			break;
		}
		if (Valuables_purse::store(container->as_actor(), obj, combine) || container->add(obj, dont_check, combine)) {
			break;
		}
		return false;
	} while (false);
	repose_items();
	gwin->set_all_dirty();
	return true;
}

const char* Mui_paperdoll::get_click_name() const {
	// A press on an empty tile names it (the click text of a gump's empty space).
	for (const Tile& t : layout()) {
		if (tile_id(t) == focus_id_ && tile_empty(t)) {
			caption_ = tile_label(t);
			return caption_.c_str();
		}
	}
	return nullptr;
}

void Mui_paperdoll::paint() {
	Paperdoll_gump::paint();
}

/*
 *  The skin pass: the title bar and the stock art as for the paperdoll, then the equipment panel.
 */
void Mui_paperdoll::paint_skin(Gump_skin& skin) {
	Paperdoll_gump::paint_skin(skin);
	const std::vector<Tile> all = layout();
	if (all.empty()) {
		return;
	}
	const Mui_theme& th   = skin.theme();
	Image_window*    iwin = gwin->get_win();
	const float      s    = Mui_theme::ui_scale(iwin->get_display_width(), iwin->get_display_height(), Mui::menu_scale());
	Mui_painter      p(skin.painter().get_buf(), th, s);
	// The strip's height in game pixels, from the text's height on the display.
	const TileRect one  = skin.to_skin(TileRect(0, 0, 1, 1));
	const int      gpx  = std::max(1, one.h);
	const int      want = (2 * p.line_height(Mui_font_role::small) + p.px(4) + gpx - 1) / gpx;
	if (want != strip_h_) {
		strip_h_ = want;
		gwin->set_all_dirty();
	}
	const TileRect band  = skin.to_skin(side_rect());
	const TileRect strip = skin.to_skin(strip_rect());
	p.fill_rect(band, th.colour(Mui_colour::panel));
	p.frame_rect(band, 1, th.colour(Mui_colour::frame));
	p.fill_rect(strip, th.colour(Mui_colour::panel));
	p.frame_rect(strip, 1, th.colour(Mui_colour::frame));
	const int radius = p.px(3);
	for (const Tile& t : all) {
		const TileRect cell   = skin.to_skin(TileRect(t.rect.x + 1, t.rect.y + 1, t.rect.w - 2, t.rect.h - 2));
		const bool     held   = tile_item(t) != nullptr;
		const bool     shared = t.spot >= 0 && Alias_spot(container->as_actor(), t.spot) != t.spot;
		p.rounded_fill(cell, radius, th.colour(shared ? Mui_colour::frame_dark : Mui_colour::panel_alt));
		p.rounded_frame(cell, radius, 1, th.colour(Mui_colour::frame));
		if (Game_object* obj = tile_item(t)) {
			if (Shape_frame* sf = obj->get_shape()) {
				const int inset = std::max(2, cell.w / 8);
				p.blit_shape(sf, TileRect(cell.x + inset, cell.y + inset, cell.w - 2 * inset, cell.h - 2 * inset), true);
			}
		} else if (!held && t.ring >= 0) {
			// A free extra ring slot: a small ring.
			const int d = cell.w / 3;
			p.rounded_frame(
					TileRect(cell.x + (cell.w - d) / 2, cell.y + (cell.h - d) / 2, d, d), d / 2, 1,
					th.colour(Mui_colour::text_dim));
		}
		if (tile_id(t) == focus_id_) {
			p.focus_ring(cell, radius);
		}
	}
	// The strip: the stats, then the name of the focused tile.
	const int m  = p.px(4);
	const int lh = p.line_height(Mui_font_role::small);
	p.text_in(
			stats_text(), TileRect(strip.x + m, strip.y + p.px(1), strip.w - 2 * m, lh), Mui_font_role::small, Mui_colour::text,
			Mui_colour::panel, Mui_align::left);
	std::string name;
	for (const Tile& t : all) {
		if (tile_id(t) == focus_id_) {
			Game_object* obj = tile_item(t);
			name             = tile_label(t) + (obj ? ": " + obj->get_name() : "");
		}
	}
	p.text_in(
			name, TileRect(strip.x + m, strip.y + p.px(1) + lh, strip.w - 2 * m, lh), Mui_font_role::small, Mui_colour::text_dim,
			Mui_colour::panel, Mui_align::left);
}

bool Mui_paperdoll::pad_navigable() const {
	return Paperdoll_gump::pad_navigable();
}

/*
 *  Gamepad targets: every tile, then the buttons of the doll. Only the doll's own buttons that exist
 *  for this character are listed.
 */
std::vector<Mui_paperdoll::Target> Mui_paperdoll::walk_targets() const {
	std::vector<Target> out;
	for (const Tile& t : layout()) {
		out.push_back({tile_id(t), t.rect});
	}

	struct Named {
		const char*  id;
		Gump_button* btn;
	};

	const Named buttons[] = {
			{ "stats",  heart_button},
            {  "disk",   disk_button},
            {"combat", combat_button},
			{"cstats", cstats_button},
            {  "halo",   halo_button},
            { "cmode",  cmode_button}
    };
	for (const Named& b : buttons) {
		if (b.btn) {
			const TileRect r = b.btn->get_rect();
			if (r.w > 0 && r.h > 0) {
				out.push_back({b.id, r});
			}
		}
	}
	if (close_game.w > 0) {
		out.push_back({"close", close_game});
	}
	return out;
}

std::string Mui_paperdoll::pad_walk_missing(int& count) const {
	const std::vector<Target> all = walk_targets();
	count                         = static_cast<int>(all.size());
	if (all.empty()) {
		return std::string();
	}
	std::vector<Pad_logic::Rect> rects;
	for (const Target& t : all) {
		rects.push_back({t.rect.x, t.rect.y, t.rect.w, t.rect.h});
	}
	std::set<int>    seen{0};
	std::vector<int> todo{0};
	while (!todo.empty()) {
		const int cur = todo.back();
		todo.pop_back();
		for (const auto d : {Pad_logic::Dir::up, Pad_logic::Dir::down, Pad_logic::Dir::left, Pad_logic::Dir::right}) {
			const int at = Pad_logic::focus_dir(rects, cur, d);
			if (at >= 0 && seen.insert(at).second) {
				todo.push_back(at);
			}
		}
	}
	std::string missing;
	for (size_t i = 0; i < all.size(); i++) {
		if (seen.count(static_cast<int>(i)) == 0) {
			missing += (missing.empty() ? "" : " ") + all[i].id;
		}
	}
	return missing;
}

bool Mui_paperdoll::focus_target(const std::string& id) {
	for (const Target& t : walk_targets()) {
		if (t.id == id) {
			focus_id_ = id;
			return true;
		}
	}
	return false;
}

/*
 *  The directions walk the focus over the tiles and buttons (the pointer follows it); the other
 *  actions are the paperdoll's (A double-clicks, X holds, B closes).
 */
bool Mui_paperdoll::pad_action(Pad_logic::Win_action a) {
	using Pad_logic::Win_action;
	if (a != Win_action::up && a != Win_action::down && a != Win_action::left && a != Win_action::right) {
		return Paperdoll_gump::pad_action(a);
	}
	const std::vector<Target> all = walk_targets();
	if (all.empty()) {
		return Paperdoll_gump::pad_action(a);
	}
	int lx = 0;
	int ly = 0;
	gwin->get_gump_man()->map_game_to_gump(this, Mouse::mouse()->get_mousex(), Mouse::mouse()->get_mousey(), lx, ly);
	std::vector<Pad_logic::Rect> rects;
	int                          current = -1;
	for (size_t i = 0; i < all.size(); i++) {
		const TileRect& r = all[i].rect;
		rects.push_back({r.x, r.y, r.w, r.h});
		if (current < 0 && (all[i].id == focus_id_ || r.has_point(lx, ly))) {
			current = static_cast<int>(i);
		}
	}
	if (current < 0) {
		rects.push_back({lx, ly, 1, 1});
		current = static_cast<int>(rects.size()) - 1;
	}
	const Pad_logic::Dir d  = a == Win_action::up     ? Pad_logic::Dir::up
							  : a == Win_action::down ? Pad_logic::Dir::down
							  : a == Win_action::left ? Pad_logic::Dir::left
													  : Pad_logic::Dir::right;
	const int            at = Pad_logic::focus_dir(rects, current, d);
	if (at < 0 || at >= static_cast<int>(all.size())) {
		return true;    // Nothing that way; the focus stays.
	}
	focus_id_ = all[size_t(at)].id;
	int gx    = 0;
	int gy    = 0;
	if (gwin->get_gump_man()->gump_to_game(
				this, all[size_t(at)].rect.x + all[size_t(at)].rect.w / 2, all[size_t(at)].rect.y + all[size_t(at)].rect.h / 2, gx,
				gy)) {
		Controller::pointer_to(gx, gy);
	}
	gwin->set_all_dirty();
	return true;
}
