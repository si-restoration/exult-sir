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
#include "Mui_world_map.h"

#include "Configuration.h"
#include "Mui_router.h"
#include "Mui_selftest.h"
#include "actors.h"
#include "effects.h"
#include "fnames.h"
#include "game.h"
#include "gamemap.h"
#include "gamewin.h"
#include "ibuf8.h"
#include "questlog.h"
#include "shapeid.h"
#include "utils.h"
#include "vgafile.h"
#include "worldmap.h"

#include <SDL3/SDL_keyboard.h>

#include <algorithm>
#include <memory>
#include <sstream>

namespace {
	// Strings (registry block 0x11D0-0x11EF, data/exultmsg.txt).
	std::string msg(int id, const char* english) {
		return Mui_window::message_or(id, english);
	}

	std::string title_text() {
		return msg(0x11D2, "World map");
	}

	std::string replace1(std::string s, const std::string& v) {
		const auto at = s.find("%1");
		if (at != std::string::npos) {
			s.replace(at, 2, v);
		}
		return s;
	}

	// The cheat map's picture: <PATCH>/minimaps.vga frame for the map, else
	// the game's sprites/cheatmap frame 1 (cheat.cc Cheat_map), 1:1 as 8-bit.
	constexpr int pic_border = 2;

	void load_backdrop(int mapnum, std::vector<uint8_t>& pix, int& w, int& h) {
		pix.clear();
		w = h = 0;
		std::unique_ptr<Vga_file> mini;
		Shape_frame*              frame = nullptr;
		if (U7exists(PATCH_MINIMAPS)) {
			mini = std::make_unique<Vga_file>(PATCH_MINIMAPS);
			if (!(frame = mini->get_shape(0, mapnum))) {
				frame = mini->get_shape(0, 0);
			}
		} else {
			const ShapeID mapid(game->get_shape("sprites/cheatmap"), 1, SF_GAME_FLX);
			frame = mapid.get_shape();
		}
		if (!frame || frame->get_width() <= 0 || frame->get_height() <= 0) {
			return;
		}
		w = frame->get_width();
		h = frame->get_height();
		Image_buffer8 tmp{unsigned(w), unsigned(h)};
		tmp.fill8(255);
		if (frame->is_rle()) {
			frame->paint_rle(&tmp, frame->get_xleft(), frame->get_yabove());
		} else {
			frame->paint(&tmp, frame->get_xleft(), frame->get_yabove());
		}
		pix.resize(size_t(w) * size_t(h));
		for (int y = 0; y < h; y++) {
			const unsigned char* row = tmp.get_bits() + size_t(y) * tmp.get_line_width();
			std::copy(row, row + w, pix.begin() + size_t(y) * size_t(w));
		}
	}

	// Marker colour per kind and role (theme roles, so every style draws).
	Mui_colour item_colour(const Mui_world_map_window::Item& it) {
		using Kind = Mui_world_map_window::Item::Kind;
		if (it.kind == Kind::place) {
			return Mui_colour::title_text;
		}
		if (it.kind == Kind::pin) {
			return Mui_colour::danger;
		}
		if (it.role == "giver") {
			return Mui_colour::accent;
		}
		if (it.role == "target") {
			return Mui_colour::warning;
		}
		return Mui_colour::success;    // step and region rows.
	}
}    // namespace

/*
 *  The map itself: the fogged picture in the largest square that fits, and
 *  the places, markers, pins and the Avatar on it. Paints only when the
 *  window is dirty; the fogged picture is composed again only when the
 *  explored area changed (World_map::revision()).
 */
class World_map_view : public Mui_widget {
public:
	explicit World_map_view(Mui_world_map_window& w) : Mui_widget("worldmap.view"), owner(w) {
		load_backdrop(w.map_num(), back, bw, bh);
	}

	void measure(Mui_painter& p, int avail_w, int& w, int& h) override {
		ignore_unused(p);
		w = avail_w;
		h = avail_w;
	}

	void paint(Mui_painter& p) override;
	bool on_mouse_down(int x, int y, int button) override;
	bool on_hover_move(int x, int y) override;

	// Screen position of a tile, and the square the picture fills.
	bool to_screen(int tx, int ty, int& sx, int& sy) const {
		if (bw <= 0 || bh <= 0 || square.w <= 0) {
			return false;
		}
		const int px = pic_border + tx * (bw - 2 * pic_border) / World_store::tiles_per_side;
		const int py = pic_border + ty * (bh - 2 * pic_border) / World_store::tiles_per_side;
		sx           = square.x + (px * square.w + square.w / 2) / bw;
		sy           = square.y + (py * square.h + square.h / 2) / bh;
		return true;
	}

	const TileRect& get_square() const {
		return square;
	}

	bool has_picture() const {
		return bw > 0 && bh > 0;
	}

private:
	Mui_world_map_window& owner;
	std::vector<uint8_t>  back;    // Backdrop, bw x bh.
	std::vector<uint8_t>  fogged;
	int                   bw = 0, bh = 0;
	unsigned              composed_rev = ~0u;
	int                   composed_fog = -1;
	TileRect              square{0, 0, 0, 0};
	int                   hover_item = -1;
	int                   item_at(int x, int y) const;
};

void World_map_view::paint(Mui_painter& p) {
	const int side  = std::max(1, std::min(rect.w, rect.h));
	square          = TileRect(rect.x + (rect.w - side) / 2, rect.y + (rect.h - side) / 2, side, side);
	const uint8 fog = p.col(Mui_colour::frame_dark);
	World_map&  wm  = World_map::get();
	if (!has_picture()) {
		p.fill_rect(square, fog);
	} else {
		if (composed_rev != wm.revision() || composed_fog != fog) {
			compose_fog(back.data(), bw, bh, pic_border, wm.store(), owner.map_num(), fog, fogged);
			composed_rev = wm.revision();
			composed_fog = fog;
		}
		p.fill_rect(square, fog);
		p.blit_scaled(fogged.data(), bw, bh, bw, square, 255);
	}
	p.frame_rect(square, std::max(1, p.px(1)), p.col(Mui_colour::frame));
	p.push_clip(square);
	const int   dot   = std::max(4, p.px(9));
	const uint8 ink   = p.col(Mui_colour::text);
	const auto& items = owner.items();
	// Places first (names), then quest markers and pins on top.
	for (int pass = 0; pass < 2; pass++) {
		for (size_t i = 0; i < items.size(); i++) {
			const auto& it       = items[i];
			const bool  is_place = it.kind == Mui_world_map_window::Item::Kind::place;
			if (is_place != (pass == 0)) {
				continue;
			}
			int sx = 0;
			int sy = 0;
			if (!to_screen(it.tx, it.ty, sx, sy)) {
				continue;
			}
			const uint8 c = p.col(item_colour(it));
			if (is_place) {
				const int tw = p.text_width(it.label, Mui_font_role::small);
				const int th = p.line_height(Mui_font_role::small);
				TileRect  box(sx - tw / 2 - p.px(3), sy - th / 2, tw + p.px(6), th);
				p.rounded_fill(box, p.px(3), fog);
				p.text_idx(it.label, box.x + p.px(3), box.y, Mui_font_role::small, c, fog);
			} else if (it.kind == Mui_world_map_window::Item::Kind::pin) {
				p.line(sx, sy, sx, sy - dot, std::max(1, p.px(2)), ink);
				p.rounded_fill(TileRect(sx - dot / 2, sy - dot - dot / 2, dot, dot), dot / 2, c);
			} else if (it.area) {
				// A lead placed at a region's centre: a ring, not a point.
				p.rounded_frame(TileRect(sx - dot, sy - dot, 2 * dot, 2 * dot), dot, std::max(1, p.px(2)), c);
			} else {
				p.rounded_fill(TileRect(sx - dot / 2 - 1, sy - dot / 2 - 1, dot + 2, dot + 2), dot / 2 + 1, ink);
				p.rounded_fill(TileRect(sx - dot / 2, sy - dot / 2, dot, dot), dot / 2, c);
			}
			if (int(i) == owner.selected_index()) {
				p.focus_ring(TileRect(sx - dot, sy - dot, 2 * dot, 2 * dot), dot);
			}
		}
	}
	// The Avatar, as the cheat map marks it: a cross.
	Game_window* gwin = Game_window::get_instance();
	Actor*       av   = gwin->get_main_actor();
	int          ax   = 0;
	int          ay   = 0;
	if (av && av->get_map_num() == owner.map_num() && to_screen(av->get_tile().tx, av->get_tile().ty, ax, ay)) {
		const int arm   = std::max(4, p.px(8));
		const int thick = std::max(2, p.px(3));
		p.fill_rect(TileRect(ax - arm, ay - thick / 2, 2 * arm + 1, thick), ink);
		p.fill_rect(TileRect(ax - thick / 2, ay - arm, thick, 2 * arm + 1), ink);
		p.fill_rect(TileRect(ax - arm + 1, ay - thick / 2 + 1, 2 * arm - 1, std::max(1, thick - 2)), p.col(Mui_colour::focus));
		p.fill_rect(TileRect(ax - thick / 2 + 1, ay - arm + 1, std::max(1, thick - 2), 2 * arm - 1), p.col(Mui_colour::focus));
	}
	p.pop_clip();
}

int World_map_view::item_at(int x, int y) const {
	const auto& items = owner.items();
	int         best  = -1;
	int         bestd = 0;
	const int   reach = std::max(8, square.w / 40);
	for (size_t i = 0; i < items.size(); i++) {
		int sx = 0;
		int sy = 0;
		if (!to_screen(items[i].tx, items[i].ty, sx, sy)) {
			continue;
		}
		const int d = std::max(std::abs(sx - x), std::abs(sy - y));
		if (d <= reach && (best < 0 || d < bestd)) {
			best  = int(i);
			bestd = d;
		}
	}
	return best;
}

bool World_map_view::on_mouse_down(int x, int y, int button) {
	if (button != 1) {
		return false;
	}
	const int i = item_at(x, y);
	if (i >= 0) {
		owner.select(i);
	}
	return true;
}

bool World_map_view::on_hover_move(int x, int y) {
	const int i = x < 0 ? -1 : item_at(x, y);
	if (i == hover_item) {
		return false;
	}
	hover_item = i;
	help       = i >= 0 ? owner.items()[size_t(i)].label : std::string();
	return true;
}

namespace {
	// The body: the map on the left, filling the height, and the list beside it.
	class Map_body : public Mui_box {
	public:
		Map_body() : Mui_box(Dir::horizontal, "worldmap.body") {}

		void measure(Mui_painter& p, int avail_w, int& w, int& h) override {
			w = avail_w;
			h = viewport(p);
		}

		void layout(Mui_painter& p) override {
			if (children.size() < 2) {
				return;
			}
			const int g       = gap_px(p);
			const int list_w  = std::clamp(rect.w * 30 / 100, std::min(p.px(200), rect.w / 2), p.px(340));
			const int map_w   = std::max(1, rect.w - list_w - g);
			children[0]->rect = TileRect(rect.x, rect.y, map_w, rect.h);
			children[0]->layout(p);
			children[1]->rect = TileRect(rect.x + map_w + g, rect.y, rect.w - map_w - g, rect.h);
			children[1]->layout(p);
		}

	private:
		int viewport(Mui_painter& p) const {
			const Mui_widget* top = this;
			while (top->parent) {
				top = top->parent;
			}
			int pad = 0;
			if (const auto* box = dynamic_cast<const Mui_box*>(parent)) {
				pad = p.px(box->pad) * 2;
			}
			return top->rect.h > 0 ? std::max(p.px(200), top->rect.h - pad) : p.px(480);
		}
	};

	// The list column: a count line and the list, which takes the rest.
	class List_column : public Mui_box {
	public:
		List_column() : Mui_box(Dir::vertical, "worldmap.side") {}

		void layout(Mui_painter& p) override {
			int       y = rect.y;
			const int g = gap_px(p);
			for (size_t i = 0; i < children.size(); i++) {
				int cw = 0;
				int ch = 0;
				children[i]->measure(p, rect.w, cw, ch);
				if (i + 1 == children.size()) {
					ch = std::max(1, rect.y + rect.h - y);
				}
				children[i]->rect = TileRect(rect.x, y, rect.w, ch);
				children[i]->layout(p);
				y += ch + g;
			}
		}
	};
}    // namespace

Mui_world_map_window::Mui_world_map_window() : Mui_window(title_text()) {
	Game_window* gwin = Game_window::get_instance();
	mapnum            = gwin->get_map() ? gwin->get_map()->get_num() : 0;
	load_items();
}

Mui_world_map_window::~Mui_world_map_window() = default;

void Mui_world_map_window::preferred_size(float& w, float& h) const {
	// The whole display (the shell clamps it).
	w = 100000;
	h = 100000;
}

std::string Mui_world_map_window::default_help() const {
	return msg(0x11DF, "Up/Down: choose   P: pin   Delete: remove pin   Esc: close");
}

void Mui_world_map_window::load_items() {
	all.clear();
	World_map& wm = World_map::get();
	// Places the Avatar has visited, in file order (regions are on map 0).
	if (mapnum == 0) {
		for (const Region_row& r : wm.places().regions()) {
			if (wm.store().visited(r.name)) {
				Item it;
				it.kind  = Item::Kind::place;
				it.label = r.name;
				it.tx    = r.cx;
				it.ty    = r.cy;
				all.push_back(it);
			}
		}
	}
	// Quest markers the journal's rule allows.
	const Quest_defs& defs = Quest_log::get_instance().get_defs();
	for (const Place_row* row : wm.markers()) {
		if (row->map != mapnum) {
			continue;
		}
		Item             it;
		const Quest_def* def = defs.find(row->quest);
		it.kind              = Item::Kind::quest;
		it.label             = def && !def->title.empty() ? def->title + ": " + row->label : row->label;
		it.role              = row->role;
		it.tx                = row->x;
		it.ty                = row->y;
		it.area              = row->fix == "region";
		all.push_back(it);
	}
	const auto& pins = wm.store().pins();
	for (size_t i = 0; i < pins.size(); i++) {
		if (pins[i].map != mapnum) {
			continue;
		}
		Item it;
		it.kind      = Item::Kind::pin;
		it.label     = pins[i].label;
		it.tx        = pins[i].tx;
		it.ty        = pins[i].ty;
		it.pin_index = int(i);
		all.push_back(it);
	}
	if (selected >= int(all.size())) {
		selected = int(all.size()) - 1;
	}
}

void Mui_world_map_window::select(int index) {
	selected = index >= 0 && index < int(all.size()) ? index : -1;
	if (auto* list = dynamic_cast<Mui_list*>(find("worldmap.list"))) {
		list->set_selected(selected, false);
	}
	if (auto* unpin = find("worldmap.unpin")) {
		unpin->enabled = selected >= 0 && all[size_t(selected)].kind == Item::Kind::pin;
	}
	set_dirty();
}

void Mui_world_map_window::refresh(const std::string& focus_id) {
	load_items();
	rebuild(focus_id);
}

void Mui_world_map_window::build(Mui_box& body) {
	auto* mb                           = body.add<Map_body>();
	mb->gap                            = 12;
	view                               = static_cast<World_map_view*>(mb->add_widget(std::make_unique<World_map_view>(*this)));
	auto* col                          = mb->add<List_column>();
	col->gap                           = 6;
	int                      counts[3] = {0, 0, 0};
	std::vector<std::string> rows;
	for (const Item& it : all) {
		counts[int(it.kind)]++;
		rows.push_back(it.label);
	}
	auto* count = col->add<Mui_label>(
			msg(0x11D3, "Places") + " " + std::to_string(counts[0]) + "   " + msg(0x11D4, "Quests") + " "
					+ std::to_string(counts[1]) + "   " + msg(0x11D5, "Pins") + " " + std::to_string(counts[2]),
			Mui_font_role::small, Mui_colour::text_dim);
	count->id = "worldmap.count";
	if (all.empty()) {
		auto* note = col->add<Mui_label>(
				msg(0x11D8, "Unexplored land is hidden. Visit a place to see it here."), Mui_font_role::body, Mui_colour::text_dim,
				true);
		note->id = "worldmap.empty";
		return;
	}
	auto* list         = col->add<Mui_list>("worldmap.list", rows, selected);
	list->visible_rows = 12;
	list->help         = default_help();
	list->on_select    = [this](int i) {
        selected = i;
        if (auto* unpin = find("worldmap.unpin")) {
            unpin->enabled = i >= 0 && all[size_t(i)].kind == Item::Kind::pin;
        }
        set_dirty();
	};
	list->paint_row = [this](Mui_painter& p, int i, const TileRect& r, bool sel) {
		const Item& it   = all[size_t(i)];
		const uint8 fill = sel ? p.col(Mui_colour::accent) : p.col(Mui_colour::panel);
		const int   d    = std::max(4, p.px(9));
		const int   x    = r.x + p.px(6);
		p.rounded_fill(
				TileRect(x, r.y + (r.h - d) / 2, d, d), it.kind == Item::Kind::place ? p.px(2) : d / 2, p.col(item_colour(it)));
		TileRect tr(x + d + p.px(8), r.y, std::max(1, r.w - d - p.px(20)), r.h);
		p.text_in_idx(
				it.label, tr, Mui_font_role::body, p.col(sel ? Mui_colour::text_on_accent : Mui_colour::text), fill,
				Mui_align::left);
	};
}

void Mui_world_map_window::build_footer(Mui_box& footer) {
	auto* pin      = footer.add<Mui_button>("worldmap.pin", msg(0x11D6, "Pin"), Mui_button::Style::secondary, [this] {
        post([this] {
            ask_pin();
        });
    });
	pin->help      = msg(0x11D1, "Pin the map here");
	auto* unpin    = footer.add<Mui_button>("worldmap.unpin", msg(0x11E5, "Remove pin"), Mui_button::Style::secondary, [this] {
        post([this] {
            ask_remove();
        });
    });
	unpin->help    = msg(0x11DA, "Remove this pin?");
	unpin->enabled = selected >= 0 && all[size_t(selected)].kind == Item::Kind::pin;
	add_standard_buttons(footer, Footer_kind::action);
}

void Mui_world_map_window::ask_pin() {
	World_map& wm = World_map::get();
	Actor*     av = Game_window::get_instance()->get_main_actor();
	if (!av) {
		return;
	}
	const Tile_coord  t    = av->get_tile();
	const Region_row* here = wm.place_at(av->get_map_num(), t.tx, t.ty);
	const std::string def  = here ? here->name : replace1(msg(0x11DB, "Pin %1"), std::to_string(wm.store().pins().size() + 1));
	const int         map  = av->get_map_num();
	show_prompt(msg(0x11D9, "Pin name") + " (" + def + ")", std::string(), [this, def, map, t](bool ok, const std::string& text) {
		if (!ok) {
			return;
		}
		const std::string label = text.empty() ? def : text;
		if (!World_map::get().add_pin(map, t.tx, t.ty, label)) {
			Game_window::get_instance()->get_effects()->center_text(msg(0x11DC, "Too many pins").c_str());
			return;
		}
		post([this] {
			selected = -1;
			load_items();
			selected = int(all.size()) - 1;
			rebuild("worldmap.list");
		});
	});
}

void Mui_world_map_window::ask_remove() {
	if (selected < 0 || all[size_t(selected)].kind != Item::Kind::pin) {
		return;
	}
	const int index = all[size_t(selected)].pin_index;
	show_confirm(msg(0x11DA, "Remove this pin?"), true, [this, index](bool yes) {
		if (yes && World_map::get().remove_pin(index)) {
			post([this] {
				selected = -1;
				refresh("worldmap.list");
			});
		}
	});
}

bool Mui_world_map_window::key_down(SDL_Keycode chr, SDL_Keycode unicode) {
	Mui_widget* f      = get_focus();
	const bool  typing = f && f->wants_text();
	if (!has_overlay() && !typing && chr != SDLK_UNKNOWN && !(SDL_GetModState() & (SDL_KMOD_CTRL | SDL_KMOD_ALT))) {
		switch (chr) {
		case SDLK_P:
			post([this] {
				ask_pin();
			});
			set_dirty();
			return true;
		case SDLK_DELETE:
		case SDLK_BACKSPACE:
			post([this] {
				ask_remove();
			});
			set_dirty();
			return true;
		case SDLK_UP:
		case SDLK_DOWN:
		case SDLK_HOME:
		case SDLK_END:
		case SDLK_PAGEUP:
		case SDLK_PAGEDOWN: {
			// Choose from the list wherever the focus is.
			Mui_widget* list = find("worldmap.list");
			if (list && f != list) {
				list->on_key(chr, int(unicode));
				set_dirty();
				return true;
			}
			break;
		}
		default:
			break;
		}
	}
	return Mui_window::key_down(chr, unicode);
}

namespace {
	// "N" exact or ">N".
	bool count_ok(const std::string& want, int got) {
		if (!want.empty() && want[0] == '>') {
			return got > std::atoi(want.c_str() + 1);
		}
		return !want.empty() && got == std::atoi(want.c_str());
	}

	// Split "NAME WITH SPACES last" into the name and the last word.
	void split_last(const std::string& rest, std::string& name, std::string& last) {
		const auto sp = rest.find_last_of(' ');
		name          = sp == std::string::npos ? std::string() : rest.substr(0, sp);
		last          = sp == std::string::npos ? rest : rest.substr(sp + 1);
	}

	int last_result = 0;
}    // namespace

bool Mui_world_map_window::run_command(const std::string& cmd, const std::string& rest, Mui_window* win) {
	if (cmd.rfind("worldmap", 0) != 0 && cmd.rfind("map-", 0) != 0 && cmd.rfind("expect-map", 0) != 0 && cmd != "avatar-goto"
		&& cmd != "avatar-walk" && cmd != "expect-worldmap-file") {
		return false;
	}
	std::istringstream args(rest);
	World_map&         wm     = World_map::get();
	Game_window*       gwin   = Game_window::get_instance();
	Main_actor*        av     = gwin->get_main_actor();
	auto*              mw     = dynamic_cast<Mui_world_map_window*>(win);
	auto               report = [&](bool ok, const std::string& got) {
        Mui_selftest::report(ok, cmd + " " + rest, got);
	};
	auto done = [&](int n) {
		last_result = n;
		std::cout << "MUI-TEST info " << cmd << " returned " << n << std::endl;
	};
	if (cmd == "worldmap") {
		// worldmap on|off: the option, in memory and the throwaway config.
		config->set("config/video/worldmap/enabled", rest == "on" ? "yes" : "no", true);
		wm.refresh_config();
	} else if (cmd == "avatar-goto") {
		// avatar-goto X Y: teleport the Avatar on its map (Main_actor::move).
		int x = 0;
		int y = 0;
		args >> x >> y;
		if (av) {
			av->move(x, y, 0, av->get_map_num());
		}
	} else if (cmd == "avatar-walk") {
		// avatar-walk DX DY N: N steps of (DX, DY) tiles, as walking does (Main_actor::step).
		int dx = 0;
		int dy = 0;
		int n  = 0;
		args >> dx >> dy >> n;
		int steps = 0;
		for (int i = 0; av && i < n; i++) {
			Tile_coord t = av->get_tile();
			t.tx += dx;
			t.ty += dy;
			steps += av->step(t, av->get_framenum(), true) ? 1 : 0;
		}
		done(steps);
	} else if (cmd == "map-quest-reset") {
		// map-quest-reset: forget the quest log (the throwaway gamedat keeps it between runs).
		U7remove(QUESTLOGTXT);
		Quest_log::get_instance().load();
	} else if (cmd == "expect-map-cell") {
		int         map = 0;
		int         cx  = 0;
		int         cy  = 0;
		std::string want;
		args >> map >> cx >> cy >> want;
		const bool got = wm.store().revealed(map, cx, cy);
		report(got == (want == "revealed"), got ? "revealed" : "fogged");
	} else if (cmd == "expect-map-avatar") {
		// expect-map-avatar revealed|fogged: the chunk the Avatar stands in.
		const Tile_coord t   = av ? av->get_tile() : Tile_coord(0, 0, 0);
		const bool       got = av && wm.store().revealed(av->get_map_num(), t.tx / 16, t.ty / 16);
		report(got == (rest == "revealed"),
			   (got ? "revealed at " : "fogged at ") + std::to_string(t.tx) + "," + std::to_string(t.ty));
	} else if (cmd == "expect-map-count") {
		int         map = 0;
		std::string want;
		args >> map >> want;
		const int got = wm.store().revealed_count(map);
		report(count_ok(want, got), std::to_string(got));
	} else if (cmd == "expect-map-place") {
		std::string name;
		std::string want;
		split_last(rest, name, want);
		const bool got = wm.store().visited(name);
		report(got == (want == "visited"), got ? "visited" : "unvisited");
	} else if (cmd == "expect-map-markers") {
		std::string want;
		args >> want;
		const auto               rows = wm.markers();
		std::vector<std::string> want_ids;
		for (std::string id; args >> id;) {
			want_ids.push_back(id);
		}
		std::string got = std::to_string(rows.size());
		bool        ok  = count_ok(want, int(rows.size()));
		for (const Place_row* r : rows) {
			got += " " + r->quest;
			if (!want_ids.empty() && std::find(want_ids.begin(), want_ids.end(), r->quest) == want_ids.end()) {
				ok = false;
			}
		}
		report(ok, got);
	} else if (cmd == "expect-map-pins") {
		std::string want;
		args >> want;
		report(count_ok(want, int(wm.store().pins().size())), std::to_string(wm.store().pins().size()));
	} else if (cmd == "map-reveal-area") {
		int map = 0;
		int x0  = 0;
		int y0  = 0;
		int x1  = 0;
		int y1  = 0;
		args >> map >> x0 >> y0 >> x1 >> y1;
		done(wm.reveal_area(map, x0, y0, x1, y1));
	} else if (cmd == "map-reveal-place") {
		done(wm.reveal_place(rest));
	} else if (cmd == "map-reveal-quests") {
		done(wm.reveal_quests());
	} else if (cmd == "expect-map-last") {
		report(count_ok(rest, last_result), std::to_string(last_result));
	} else if (cmd == "map-pin-add") {
		int         tx = 0;
		int         ty = 0;
		std::string label;
		args >> tx >> ty;
		std::getline(args, label);
		const auto lb = label.find_first_not_of(' ');
		label         = lb == std::string::npos ? std::string() : label.substr(lb);
		done(wm.add_pin(av ? av->get_map_num() : 0, tx, ty, label) ? 1 : 0);
	} else if (cmd == "map-pin-remove") {
		int i = 0;
		args >> i;
		done(wm.remove_pin(i) ? 1 : 0);
	} else if (cmd == "expect-worldmap-file") {
		const bool got = U7exists(GAMEDAT_WORLDMAP);
		report(got == (rest == "present"), got ? "present" : "absent");
	} else if (!mw) {
		report(false, "no world map window");
	} else if (cmd == "map-select") {
		int i = 0;
		args >> i;
		mw->select(i);
	} else if (cmd == "expect-map-selected") {
		const int   i   = mw->selected_index();
		const auto& it  = mw->items();
		std::string got = i >= 0 && i < int(it.size()) ? it[size_t(i)].label : std::string("none");
		report(got == rest, got);
	} else if (cmd == "expect-map-list") {
		// expect-map-list TEXT yes|no: a list row that contains TEXT.
		std::string text;
		std::string want;
		split_last(rest, text, want);
		bool found = false;
		for (const Item& it : mw->items()) {
			found = found || it.label.find(text) != std::string::npos;
		}
		report(found == (want == "yes"), found ? "listed" : "not listed");
	} else if (cmd == "expect-map-fill") {
		// expect-map-fill PCT: the window covers at least PCT% of the display each way.
		int pct = 0;
		args >> pct;
		const TileRect& fr = mw->get_frame_rect();
		Image_window*   iw = gwin->get_win();
		const int       dw = iw->get_display_width();
		const int       dh = iw->get_display_height();
		const bool      ok = dw > 0 && dh > 0 && fr.w * 100 >= pct * dw && fr.h * 100 >= pct * dh;
		report(ok, std::to_string(fr.w) + "x" + std::to_string(fr.h) + " of " + std::to_string(dw) + "x" + std::to_string(dh));
	} else {
		report(false, "unknown world map command");
	}
	return true;
}
