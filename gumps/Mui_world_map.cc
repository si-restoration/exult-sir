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
#include "Mui_theme.h"
#include "Mui_world_icons.h"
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
#include "worldmap_art.h"

#include <SDL3/SDL_keyboard.h>

#include <algorithm>
#include <map>
#include <memory>
#include <sstream>
#include <tuple>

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

	void load_backdrop_uncached(int mapnum, std::vector<uint8_t>& pix, int& w, int& h) {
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

	// The picture is built once per map and game, then reused every time the window opens.
	struct Backdrop {
		std::vector<uint8_t> pix;
		int                  w = 0, h = 0;
	};

	void load_backdrop(int mapnum, std::vector<uint8_t>& pix, int& w, int& h) {
		static std::map<std::pair<int, int>, Backdrop> cache;
		const auto                                     key = std::make_pair(int(Game::get_game_type()), mapnum);
		auto                                           at  = cache.find(key);
		if (at == cache.end()) {
			Backdrop b;
			load_backdrop_uncached(mapnum, b.pix, b.w, b.h);
			at = cache.emplace(key, std::move(b)).first;
		}
		pix = at->second.pix;
		w   = at->second.w;
		h   = at->second.h;
	}

	// The style the map is painted in: the menu style (Classic, Enhanced = "ultima", Modern and any mod theme).
	Art_style art_style() {
		const std::string s = Mui::menu_style();
		return s == "classic" ? Art_style::classic : s == "ultima" ? Art_style::enhanced : Art_style::modern;
	}

	// The day palette as the art passes want it (built once).
	const Art_palette& art_palette() {
		static Art_palette pal;
		static bool        ready = false;
		if (!ready) {
			for (int i = 0; i < 256; i++) {
				pal.rgb[i] = Mui_theme::index_rgb(uint8(i));
			}
			ready = true;
		}
		return pal;
	}

	// The graded picture, built once per game, map and style.
	const std::vector<uint8_t>& graded_backdrop(int mapnum, Art_style style, const std::vector<uint8_t>& raw, int w, int h) {
		static std::map<std::tuple<int, int, int>, std::vector<uint8_t>> cache;
		const auto key = std::make_tuple(int(Game::get_game_type()), mapnum, int(style));
		auto       at  = cache.find(key);
		if (at == cache.end()) {
			std::vector<uint8_t> g;
			grade_backdrop(raw.data(), w, h, art_palette(), style, g);
			at = cache.emplace(key, std::move(g)).first;
		}
		return at->second;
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
		load_backdrop(w.map_num(), raw, bw, bh);
	}

	void measure(Mui_painter& p, int avail_w, int& w, int& h) override {
		ignore_unused(p);
		w = avail_w;
		h = avail_w;
	}

	void paint(Mui_painter& p) override;
	bool on_mouse_down(int x, int y, int button) override;
	bool on_hover_move(int x, int y) override;

	bool on_wheel(int x, int y, int dy) override;

	// Picture pixel of a tile.
	void to_picture(int tx, int ty, int& px, int& py) const {
		px = pic_border + tx * (bw - 2 * pic_border) / World_store::tiles_per_side;
		py = pic_border + ty * (bh - 2 * pic_border) / World_store::tiles_per_side;
	}

	// Screen position of a tile. The picture is drawn at 'scale' screen pixels per picture pixel from (cam.ox, cam.oy).
	bool to_screen(int tx, int ty, int& sx, int& sy) const {
		if (bw <= 0 || bh <= 0 || scale <= 0) {
			return false;
		}
		int px = 0;
		int py = 0;
		to_picture(tx, ty, px, py);
		sx = origin_x + int((float(px - owner.cam.ox) + 0.5f) * scale);
		sy = origin_y + int((float(py - owner.cam.oy) + 0.5f) * scale);
		return true;
	}

	void zoom_to(int zoom, int sx, int sy);
	void pan(int dx, int dy);
	void center_on(int tx, int ty);

	const TileRect& get_square() const {
		return square;
	}

	bool has_picture() const {
		return bw > 0 && bh > 0;
	}

	// Self-test: see Mui_world_map_window::fog_check.
	bool fog_check(std::string& got);

private:
	Mui_world_map_window& owner;
	std::vector<uint8_t>  raw;       // Backdrop as stored, bw x bh.
	std::vector<uint8_t>  fogged;    // Soft fog over the graded picture, (bw * fog_ss) x (bh * fog_ss).
	Art_style             composed_style = Art_style::classic;
	constexpr static int  fog_ss         = 3;
	int                   bw = 0, bh = 0;
	unsigned              composed_rev = ~0u;
	int                   composed_fog = -1;
	TileRect              square{0, 0, 0, 0};
	int                   hover_item = -1;
	float                 scale      = 0;                // Screen pixels per picture pixel.
	int                   origin_x = 0, origin_y = 0;    // Screen position of picture pixel (cam.ox, cam.oy).
	void                  fit(const TileRect& r);
	int                   item_at(int x, int y) const;
};

// Work out the scale and where the picture starts: zoom 1 fits the island in the view (letterboxed, never
// stretched); more zoom fills the view and clamps the pan so the view stays on the picture.
void World_map_view::fit(const TileRect& r) {
	auto& cam = owner.cam;
	cam.zoom  = std::clamp(cam.zoom, 1, Mui_world_map_window::max_zoom);
	if (bw <= 0 || bh <= 0) {
		scale = 0;
		return;
	}
	scale          = std::min(float(r.w) / float(bw), float(r.h) / float(bh)) * float(cam.zoom);
	const float pw = float(bw) * scale;
	const float ph = float(bh) * scale;
	if (pw <= float(r.w)) {
		cam.ox = 0;
	} else {
		cam.ox = std::clamp(cam.ox, 0, std::max(0, bw - int(float(r.w) / scale)));
	}
	if (ph <= float(r.h)) {
		cam.oy = 0;
	} else {
		cam.oy = std::clamp(cam.oy, 0, std::max(0, bh - int(float(r.h) / scale)));
	}
	origin_x = r.x + (pw < float(r.w) ? (r.w - int(pw)) / 2 : 0);
	origin_y = r.y + (ph < float(r.h) ? (r.h - int(ph)) / 2 : 0);
}

void World_map_view::zoom_to(int zoom, int sx, int sy) {
	// Keep the picture pixel under (sx, sy) where it is.
	fit(rect);
	if (scale <= 0) {
		return;
	}
	const float fx = float(owner.cam.ox) + float(sx - origin_x) / scale;
	const float fy = float(owner.cam.oy) + float(sy - origin_y) / scale;
	owner.cam.zoom = std::clamp(zoom, 1, Mui_world_map_window::max_zoom);
	fit(rect);
	owner.cam.ox = int(fx - float(sx - rect.x) / scale);
	owner.cam.oy = int(fy - float(sy - rect.y) / scale);
	fit(rect);
	owner.set_dirty();
}

void World_map_view::pan(int dx, int dy) {
	fit(rect);
	const int step = std::max(1, int(float(std::min(rect.w, rect.h)) / 4 / std::max(scale, 0.01f)));
	owner.cam.ox += dx * step;
	owner.cam.oy += dy * step;
	fit(rect);
	owner.set_dirty();
}

void World_map_view::center_on(int tx, int ty) {
	if (bw <= 0) {
		return;
	}
	fit(rect);
	int px = 0;
	int py = 0;
	to_picture(tx, ty, px, py);
	owner.cam.ox = px - int(float(rect.w) / 2 / scale);
	owner.cam.oy = py - int(float(rect.h) / 2 / scale);
	fit(rect);
	owner.set_dirty();
}

bool World_map_view::on_wheel(int x, int y, int dy) {
	zoom_to(owner.cam.zoom + (dy > 0 ? 1 : -1), x, y);
	return true;
}

void World_map_view::paint(Mui_painter& p) {
	fit(rect);
	const uint8 fog = p.col(Mui_colour::frame_dark);
	p.fill_rect(rect, fog);
	if (has_picture()) {
		// The part of the picture on show, scaled up by whole screen pixels per picture pixel.
		const int sw = std::min(bw - owner.cam.ox, int(float(rect.x + rect.w - origin_x) / scale) + 1);
		const int sh = std::min(bh - owner.cam.oy, int(float(rect.y + rect.h - origin_y) / scale) + 1);
		square       = TileRect(origin_x, origin_y, int(float(sw) * scale), int(float(sh) * scale));
	} else {
		square = rect;
	}
	World_map& wm = World_map::get();
	if (has_picture()) {
		const Art_style style = art_style();
		if (composed_rev != wm.revision() || composed_fog != fog || composed_style != style) {
			const std::vector<uint8_t>& graded = graded_backdrop(owner.map_num(), style, raw, bw, bh);
			compose_fog_soft(
					graded.data(), bw, bh, pic_border, wm.store(), owner.map_num(), style, art_palette(), fog, fog_ss, fogged);
			composed_rev   = wm.revision();
			composed_fog   = fog;
			composed_style = style;
		}
		const int sw = std::min(bw - owner.cam.ox, int(float(square.w) / scale + 0.5f));
		const int sh = std::min(bh - owner.cam.oy, int(float(square.h) / scale + 0.5f));
		p.push_clip(rect);
		p.blit_scaled(
				fogged.data() + size_t(owner.cam.oy * fog_ss) * size_t(bw * fog_ss) + size_t(owner.cam.ox * fog_ss), sw * fog_ss,
				sh * fog_ss, bw * fog_ss, square, 255);
		p.pop_clip();
	}
	p.frame_rect(rect, std::max(1, p.px(1)), p.col(Mui_colour::frame));
	p.push_clip(rect);
	const int   isize = map_icon_size(p);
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
			const Mui_colour col = item_colour(it);
			draw_map_icon(p, it.icon, sx, sy, isize, col, Mui_colour::frame_dark, Mui_colour::text);
			if (is_place) {
				// The name sits under the glyph.
				const int tw = p.text_width(it.label, Mui_font_role::small);
				const int th = p.line_height(Mui_font_role::small);
				TileRect  box(sx - tw / 2 - p.px(3), sy + isize / 2 + p.px(1), tw + p.px(6), th);
				p.rounded_fill(box, p.px(3), fog);
				p.text_idx(it.label, box.x + p.px(3), box.y, Mui_font_role::small, p.col(col), fog);
			}
			if (int(i) == owner.selected_index()) {
				const int top = it.icon == Map_icon::pin ? sy - isize / 2 : sy;
				p.focus_ring(TileRect(sx - isize, top - isize, 2 * isize, 2 * isize), isize);
			}
		}
	}
	// The Avatar: an arrow that points the way the Avatar faces.
	Game_window* gwin = Game_window::get_instance();
	Actor*       av   = gwin->get_main_actor();
	int          ax   = 0;
	int          ay   = 0;
	if (av && av->get_map_num() == owner.map_num() && to_screen(av->get_tile().tx, av->get_tile().ty, ax, ay)) {
		draw_map_avatar(p, ax, ay, isize + isize / 4, av->get_dir_facing());
	}
	p.pop_clip();
}

// The spoiler rule, measured: compose the fog again over a different picture and compare. Every pixel of an
// unexplored chunk must be the same, so none of them carries a backdrop pixel. 'got' tells the counts.
bool World_map_view::fog_check(std::string& got) {
	if (fogged.empty() || bw <= 0) {
		got = "no fog image";
		return false;
	}
	std::vector<uint8_t> other(raw.size());
	for (size_t i = 0; i < other.size(); i++) {
		other[i] = uint8_t((i * 7 + 3) % Art_palette::usable);
	}
	std::vector<uint8_t> graded;
	std::vector<uint8_t> again;
	grade_backdrop(other.data(), bw, bh, art_palette(), composed_style, graded);
	World_map& wm = World_map::get();
	compose_fog_soft(
			graded.data(), bw, bh, pic_border, wm.store(), owner.map_num(), composed_style, art_palette(), uint8_t(composed_fog),
			fog_ss, again);
	const int   W    = bw * fog_ss;
	const int   span = bw - 2 * pic_border;
	const int   spy  = bh - 2 * pic_border;
	long        fogs = 0;
	long        bad  = 0;
	long        soft = 0;
	const auto& mine = graded_backdrop(owner.map_num(), composed_style, raw, bw, bh);
	for (int y = 0; y < bh * fog_ss; y++) {
		const int py = y / fog_ss;
		const int ty = std::clamp((py - pic_border) * World_store::tiles_per_side / spy, 0, World_store::tiles_per_side - 1);
		for (int x = 0; x < W; x++) {
			const int px = x / fog_ss;
			const int tx = std::clamp((px - pic_border) * World_store::tiles_per_side / span, 0, World_store::tiles_per_side - 1);
			const size_t at = size_t(y) * W + x;
			if (!wm.store().revealed(owner.map_num(), tx / World_store::tiles_per_chunk, ty / World_store::tiles_per_chunk)) {
				fogs++;
				bad += fogged[at] != again[at] ? 1 : 0;
				if (composed_style == Art_style::classic) {
					bad += fogged[at] != uint8_t(composed_fog) ? 1 : 0;
				}
			} else if (fogged[at] != mine[size_t(py) * bw + px]) {
				soft++;
			}
		}
	}
	got = "fog pixels " + std::to_string(fogs) + ", carrying backdrop " + std::to_string(bad) + ", soft edge "
		  + std::to_string(soft);
	return bad == 0;
}

bool Mui_world_map_window::fog_check(std::string& got) {
	return view ? view->fog_check(got) : (got = "no view", false);
}
int World_map_view::item_at(int x, int y) const {
	const auto& items = owner.items();
	int         best  = -1;
	int         bestd = 0;
	const int   reach = std::max(8, std::min(rect.w, rect.h) / 40);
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
			const int list_w  = std::clamp(rect.w * 24 / 100, std::min(p.px(190), rect.w / 2), p.px(320));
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

const TileRect& Mui_world_map_window::view_rect() const {
	static const TileRect none(0, 0, 0, 0);
	return view ? view->rect : none;
}

bool Mui_world_map_window::has_terrain() const {
	return view && view->has_picture();
}

void Mui_world_map_window::preferred_size(float& w, float& h) const {
	// The whole display (the shell clamps it).
	w = 100000;
	h = 100000;
}

std::string Mui_world_map_window::default_help() const {
	return msg(0x11DF, "Up/Down: choose   +/-: zoom   Left/Right, Shift+Up/Down: pan   P: pin   Esc: close");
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
				it.icon  = r.kind == Place_kind::town      ? Map_icon::town
						   : r.kind == Place_kind::dungeon ? Map_icon::dungeon
						   : r.kind == Place_kind::shrine  ? Map_icon::shrine
						   : r.kind == Place_kind::poi     ? Map_icon::poi
														   : Map_icon::place;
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
		it.icon              = it.area || (row->role != "giver" && row->role != "target") ? Map_icon::quest_step
							   : row->role == "giver"                                     ? Map_icon::quest_giver
																						  : Map_icon::quest_target;
		all.push_back(it);
	}
	const auto& pins = wm.store().pins();
	for (size_t i = 0; i < pins.size(); i++) {
		if (pins[i].map != mapnum) {
			continue;
		}
		Item it;
		it.kind      = Item::Kind::pin;
		it.icon      = Map_icon::pin;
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
        select(i);
        if (auto* unpin = find("worldmap.unpin")) {
            unpin->enabled = i >= 0 && all[size_t(i)].kind == Item::Kind::pin;
        }
	};
	list->paint_row = [this](Mui_painter& p, int i, const TileRect& r, bool sel) {
		const Item& it   = all[size_t(i)];
		const uint8 fill = sel ? p.col(Mui_colour::accent) : p.col(Mui_colour::panel);
		const int   d    = std::max(map_icon_min, std::min(map_icon_size(p), r.h));
		const int   x    = r.x + p.px(6);
		draw_map_icon(
				p, it.icon, x + d / 2, it.icon == Map_icon::pin ? r.y + (r.h + d) / 2 : r.y + r.h / 2, d, item_colour(it),
				Mui_colour::frame_dark, Mui_colour::text);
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
		case SDLK_PLUS:
		case SDLK_EQUALS:
		case SDLK_KP_PLUS:
		case SDLK_MINUS:
		case SDLK_KP_MINUS:
		case SDLK_Z:
			if (view) {
				const int       dir = (chr == SDLK_MINUS || chr == SDLK_KP_MINUS) ? -1 : 1;
				const TileRect& r   = view->rect;
				// Z cycles 1, 2, 4, 8 and back (one key for a pad).
				const int z = chr == SDLK_Z ? (cam.zoom >= max_zoom ? 1 : cam.zoom * 2) : cam.zoom + dir;
				view->zoom_to(z, r.x + r.w / 2, r.y + r.h / 2);
			}
			return true;
		case SDLK_LEFT:
		case SDLK_RIGHT:
			if (view && cam.zoom > 1) {
				view->pan(chr == SDLK_LEFT ? -1 : 1, 0);
				return true;
			}
			break;
		case SDLK_UP:
		case SDLK_DOWN:
			if (view && cam.zoom > 1 && (SDL_GetModState() & SDL_KMOD_SHIFT)) {
				view->pan(0, chr == SDLK_UP ? -1 : 1);
				return true;
			}
			[[fallthrough]];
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
	} else if (cmd == "map-zoom") {
		mw->cam.zoom = std::clamp(std::atoi(rest.c_str()), 1, Mui_world_map_window::max_zoom);
		mw->set_dirty();
	} else if (cmd == "expect-map-zoom") {
		report(mw->cam.zoom == std::atoi(rest.c_str()), std::to_string(mw->cam.zoom));
	} else if (cmd == "expect-map-terrain") {
		// expect-map-terrain yes|no: a backdrop picture is loaded and, with nothing explored, still part visible.
		report(mw->has_terrain() == (rest == "yes"), mw->has_terrain() ? "terrain" : "no terrain");
	} else if (cmd == "expect-map-fog") {
		// expect-map-fog clean|soft: no unexplored pixel carries a backdrop pixel (clean); and, for soft, some
		// explored pixel next to the fog is between fog and land.
		std::string got;
		bool        ok = mw->fog_check(got);
		if (rest == "soft") {
			ok = ok && got.find("soft edge 0") == std::string::npos;
		}
		report(ok, got);
	} else if (cmd == "expect-map-icon") {
		// expect-map-icon LABEL town|dungeon|shrine|poi|giver|target|step|pin|place: the glyph a list row uses.
		std::string name;
		std::string want;
		split_last(rest, name, want);
		static const char* const names[]
				= {"town", "dungeon", "shrine", "poi", "giver", "target", "step", "pin", "avatar", "place"};
		std::string got = "not listed";
		for (const Item& it : mw->items()) {
			if (it.label.find(name) != std::string::npos) {
				got = names[int(it.icon)];
				break;
			}
		}
		report(got == want, got);
	} else if (cmd == "expect-map-view") {
		// expect-map-view PCT: the map view takes at least PCT% of the window's height and 55% of its width.
		int pct = 0;
		args >> pct;
		const TileRect& vr = mw->view_rect();
		const TileRect& fr = mw->get_frame_rect();
		report(fr.h > 0 && vr.h * 100 >= pct * fr.h && vr.w * 100 >= 55 * fr.w,
			   std::to_string(vr.w) + "x" + std::to_string(vr.h) + " in " + std::to_string(fr.w) + "x" + std::to_string(fr.h));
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
