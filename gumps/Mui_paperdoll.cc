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
#include "Mui_font.h"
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
#include <cstdio>
#include <map>
#include <set>
#include <string>

namespace {
	constexpr int slot_spots = 17;    // Head to gloves; the usecode container has no tile.
	constexpr int grid_cols  = 8;     // The tile grid (paperdoll_slot, set 5): left column, 6 plate columns, right column.
	// Reference sizes (pixels at geometry scale 1) of the window's parts.
	constexpr float ref_tile  = 52;
	constexpr float ref_gap   = 6;
	constexpr float ref_pad   = 12;
	constexpr float ref_stats = 220;
	// The window is about this big at scale 1, to fit it to the display (a rough size: the loop in plan() settles it).
	constexpr float ref_w = 730;
	constexpr float ref_h = 474;
	// Text never goes below this scale, so it stays readable on the smallest displays.
	constexpr float   min_text_scale = 0.45f;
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

	/*
	 *  The code-drawn pictograms of the empty slots: strokes on a 100 x 100 grid. A gumps.vga shape
	 *  (gump_info.txt, paperdoll_glyph) replaces one.
	 */
	using Pt = std::pair<int, int>;

	struct Stroke {
		std::vector<Pt> pts;
		bool            closed = false;
	};

	Stroke Circle(int cx, int cy, int r) {
		Stroke s;
		s.closed = true;
		for (int i = 0; i < 16; i++) {
			const double a = 2.0 * 3.14159265358979 * i / 16.0;
			s.pts.emplace_back(cx + int(std::lround(r * std::cos(a))), cy + int(std::lround(r * std::sin(a))));
		}
		return s;
	}

	Stroke Poly(std::vector<Pt> pts, bool closed = true) {
		Stroke s;
		s.pts    = std::move(pts);
		s.closed = closed;
		return s;
	}

	const std::vector<Stroke>& Glyph_strokes(int key) {
		static const std::map<int, std::vector<Stroke>> table = {
				{				 head,
				 {Poly({{22, 72}, {22, 46}, {30, 26}, {50, 16}, {70, 26}, {78, 46}, {78, 72}}), Poly({{22, 54}, {78, 54}}, false),
                 Poly({{50, 54}, {50, 72}}, false)}																							},
				{             earrings,
				 {Poly({{35, 16}, {35, 36}}, false), Poly({{65, 16}, {65, 36}}, false), Circle(35, 46, 9), Circle(65, 46, 9),
                 Circle(35, 70, 5), Circle(65, 70, 5)}																						 },
				{               amulet,									   {Poly({{18, 18}, {50, 66}, {82, 18}}, false), Circle(50, 78, 11)}},
				{                cloak, {Poly({{34, 14}, {66, 14}, {84, 86}, {50, 72}, {16, 86}}), Poly({{34, 14}, {50, 28}, {66, 14}}, false)}},
				{                torso,
				 {Poly({{30, 16},
                 {40, 16},
                 {50, 28},
                 {60, 16},
                 {70, 16},
                 {88, 32},
                 {78, 52},
                 {70, 46},
                 {70, 86},
                 {30, 86},
                 {30, 46},
                 {22, 52},
                 {12, 32}})}																												   },
				{               gloves,
				 {Poly({{30, 88},
                 {30, 52},
                 {22, 40},
                 {32, 34},
                 {38, 46},
                 {40, 18},
                 {48, 18},
                 {50, 40},
                 {54, 14},
                 {62, 14},
                 {62, 40},
                 {68, 22},
                 {76, 26},
                 {70, 50},
                 {72, 88}})}																												   },
				{              back_2h,
				 {Poly({{18, 18}, {82, 82}}, false), Poly({{82, 18}, {18, 82}}, false), Poly({{12, 30}, {30, 12}}, false),
                 Poly({{70, 12}, {88, 30}}, false)}																							},
				{               quiver,
				 {Poly({{38, 22}, {62, 22}, {62, 90}, {38, 90}}), Poly({{44, 8}, {44, 22}}, false),
                 Poly({{50, 4}, {50, 22}}, false), Poly({{56, 8}, {56, 22}}, false)}                                                           },
				{             backpack,
				 {Poly({{26, 36}, {74, 36}, {82, 88}, {18, 88}}), Poly({{38, 36}, {38, 20}, {62, 20}, {62, 36}}, false),
                 Poly({{34, 60}, {66, 60}}, false)}																							},
				{                rhand,
				 {Poly({{50, 8}, {50, 70}}, false), Poly({{32, 70}, {68, 70}}, false), Poly({{50, 70}, {50, 90}}, false),
                 Poly({{44, 8}, {50, 2}, {56, 8}}, false)}																					 },
				{                lhand,           {Poly({{20, 18}, {80, 18}, {80, 56}, {50, 90}, {20, 56}}), Poly({{50, 18}, {50, 74}}, false)}},
				{				 belt,        {Poly({{10, 40}, {90, 40}, {90, 60}, {10, 60}}), Poly({{42, 34}, {58, 34}, {58, 66}, {42, 66}})}},
				{				 legs,
				 {Poly({{28, 12}, {72, 12}, {78, 88}, {56, 88}, {50, 42}, {44, 88}, {22, 88}}), Poly({{28, 24}, {72, 24}}, false)}             },
				{				 feet,									{Poly({{34, 12}, {58, 12}, {58, 54}, {86, 72}, {86, 88}, {34, 88}})}},
				// The ring (spots 4 and 7 and the extra ring slots).
				{Paperdoll_glyph::ring,                                    {Circle(50, 64, 24), Poly({{50, 14}, {62, 28}, {50, 42}, {38, 28}})}},
		};
		static const std::vector<Stroke> none;
		const auto                       it = table.find(key);
		return it != table.end() ? it->second : none;
	}

	// The glyph key of a spot: fingers share the ring; the second back spot shares the first.
	int Glyph_key(int spot) {
		if (spot == lfinger || spot == rfinger) {
			return Paperdoll_glyph::ring;
		}
		if (spot == back_shield) {
			return back_2h;
		}
		return spot;
	}

	// The gumps.vga frame the player's art gives a glyph key, or nullptr.
	Shape_frame* Glyph_shape(int key) {
		int frame = 0;
		int shape = Gump_info::get_paperdoll_glyph(key, &frame);
		if (shape < 0 && (key == lfinger || key == rfinger)) {
			shape = Gump_info::get_paperdoll_glyph(Paperdoll_glyph::ring, &frame);
		}
		// Only a shape and frame the gumps file (with the patch folder's) really has.
		if (shape <= 0 || frame < 0 || shape >= Shape_manager::get_instance()->get_file(SF_GUMPS_VGA).get_num_shapes()) {
			return nullptr;
		}
		const ShapeID sid(shape, frame, SF_GUMPS_VGA);
		if (frame >= sid.get_num_frames()) {
			return nullptr;
		}
		return sid.get_shape();
	}

	// A shape frame painted 1:1 into a scratch buffer, then scaled by a whole number into r (centred) when it
	// fits at least once, else scaled to fit: the pixel art stays sharp.
	void Blit_whole(Mui_painter& p, Shape_frame* frame, const TileRect& r) {
		if (!frame || r.w <= 0 || r.h <= 0) {
			return;
		}
		const int fw = frame->get_width();
		const int fh = frame->get_height();
		if (fw <= 0 || fh <= 0) {
			return;
		}
		const int k = std::min(r.w / fw, r.h / fh);
		if (k < 1) {
			p.blit_shape(frame, r, true);
			return;
		}
		Image_buffer8 tmp{unsigned(fw), unsigned(fh)};
		tmp.fill8(255);
		if (frame->is_rle()) {
			frame->paint_rle(&tmp, frame->get_xleft(), frame->get_yabove());
		} else {
			frame->paint(&tmp, frame->get_xleft(), frame->get_yabove());
		}
		const TileRect dst(r.x + (r.w - fw * k) / 2, r.y + (r.h - fh * k) / 2, fw * k, fh * k);
		p.blit_scaled(tmp.get_bits(), fw, fh, int(tmp.get_line_width()), dst, 255);
	}

	void Draw_strokes(Mui_painter& p, const std::vector<Stroke>& strokes, const TileRect& r, int thick, uint8 c) {
		auto at = [&](const Pt& q) {
			return Pt(r.x + q.first * r.w / 100, r.y + q.second * r.h / 100);
		};
		for (const Stroke& s : strokes) {
			for (size_t i = 0; i + 1 < s.pts.size(); i++) {
				const Pt a = at(s.pts[i]);
				const Pt b = at(s.pts[i + 1]);
				p.line(a.first, a.second, b.first, b.second, thick, c);
			}
			if (s.closed && s.pts.size() > 2) {
				const Pt a = at(s.pts.back());
				const Pt b = at(s.pts.front());
				p.line(a.first, a.second, b.first, b.second, thick, c);
			}
		}
	}

	// Where on the doll (fractions of its body box) a spot's tile points to.
	bool Anchor_of(int spot, float& fx, float& fy) {
		switch (spot) {
		case head:
			fx = 0.50f;
			fy = 0.06f;
			return true;
		case earrings:
			fx = 0.58f;
			fy = 0.10f;
			return true;
		case amulet:
			fx = 0.50f;
			fy = 0.20f;
			return true;
		case cloak:
			fx = 0.30f;
			fy = 0.32f;
			return true;
		case torso:
			fx = 0.50f;
			fy = 0.38f;
			return true;
		case gloves:
			fx = 0.22f;
			fy = 0.52f;
			return true;
		case back_2h:
			fx = 0.72f;
			fy = 0.20f;
			return true;
		case quiver:
			fx = 0.70f;
			fy = 0.30f;
			return true;
		case backpack:
			fx = 0.66f;
			fy = 0.42f;
			return true;
		case rhand:
			fx = 0.80f;
			fy = 0.52f;
			return true;
		case lhand:
			fx = 0.20f;
			fy = 0.60f;
			return true;
		case belt:
			fx = 0.52f;
			fy = 0.55f;
			return true;
		default:
			return false;
		}
	}

	// The widest label of the stats panel and the widest value beside it, at a text scale.
	int stats_text_w(const Mui_theme& th, float ts, bool compact) {
		const auto&          spec = th.font(compact ? Mui_font_role::small : Mui_font_role::body);
		const Mui_text_font* f    = Mui_fonts::get().pick(spec.face, int(std::lround(float(spec.px) * ts)));
		if (!f) {
			return 0;
		}
		int lw = 0;
		for (const auto& [id, en] : std::initializer_list<std::pair<int, const char*>>{
					 {0xF23,       "Armour"},
					 {0xF24,       "Weight"},
					 {0xF25,     "Strength"},
					 {0xF36,    "Dexterity"},
					 {0xF37, "Intelligence"},
					 {0xF38,       "Combat"},
					 {0xF34,       "Health"}
        }) {
			lw = std::max(lw, f->width(Msg(id, en)));
		}
		return lw + f->width("  888/888");
	}

	// Ordered-dither thresholds, 4 x 4.
	constexpr int bayer[4][4] = {
			{ 0,  8,  2, 10},
            {12,  4, 14,  6},
            { 3, 11,  1,  9},
            {15,  7, 13,  5}
    };
}    // namespace

bool Mui_paperdoll::wanted() {
	std::string style;
	config->value("config/gameplay/paperdoll/style", style, "classic");
	return style == "themed" && Gump_theme::current() != nullptr;
}

Mui_paperdoll::Mui_paperdoll(Container_game_object* cont, int initx, int inity, int shnum)
		: Paperdoll_gump(cont, initx, inity, shnum) {
	themed = true;
	repose_items();
	initial_position();
	place_buttons();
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
 *  The geometry. Everything is in display pixels from the window's top left, and follows from the display's
 *  size, the theme and the Menu size: the window is as big as it needs to be (about 70% of the display's
 *  height, 66% of its width at most), so the doll, the tiles and the stats keep their proportions from
 *  320x200 to an ultrawide. Tiles sit on an 8 x 7 grid (paperdoll_slot, set 5), the plate in the middle six
 *  columns, the stats panel at the right.
 */
bool Mui_paperdoll::plan(Plan& L) const {
	std::shared_ptr<const Mui_theme> th = Gump_theme::current();
	if (!th || !gwin) {
		return false;
	}
	Image_window* iwin = gwin->get_win();
	const int     dw   = iwin->get_display_width();
	const int     dh   = iwin->get_display_height();
	float         ps   = std::min(0.70f * float(dh) / ref_h, 0.66f * float(dw) / ref_w) * float(Mui::menu_scale()) / 100.0f;
	ps                 = std::clamp(ps, 0.2f, 4.0f);
	for (int i = 0; i < 8; i++) {
		L.theme          = th;
		L.ps             = ps;
		L.ts             = std::max(ps, min_text_scale);
		L.fb             = Mui_window::frame_border(*th, ps);
		L.pad            = L.px(ref_pad);
		L.tile           = L.px(ref_tile);
		L.gap            = L.px(ref_gap);
		L.pitch          = L.tile + L.gap;
		L.title_h        = L.px(th->metrics.title_h);
		L.panel_gap      = L.px(ref_pad);
		const int grid_w = grid_cols * L.pitch - L.gap;
		const int grid_h = 7 * L.pitch - L.gap;
		L.body_x         = L.fb + L.pad;
		L.body_y         = L.fb + L.title_h + L.pad;
		// As wide as its longest row needs, but never wider than the tile grid (the proportions hold on small displays).
		L.stats_w = std::max(L.px(ref_stats), std::min(stats_text_w(*th, L.ts, ps < 0.5f) + 2 * L.px(10), grid_w * 9 / 10));
		L.w       = 2 * (L.fb + L.pad) + grid_w + L.panel_gap + L.stats_w;
		L.h       = 2 * L.fb + L.title_h + 2 * L.pad + grid_h;
		if (L.w <= int(0.80f * float(dw)) && L.h <= int(0.80f * float(dh))) {
			break;
		}
		ps *= 0.80f * std::min(float(dw) / float(L.w), float(dh) / float(L.h));
		ps = std::max(0.15f, ps);
	}
	const int grid_w = grid_cols * L.pitch - L.gap;
	L.plate          = TileRect(L.body_x + L.pitch, L.body_y, 6 * L.pitch - L.gap, 6 * L.pitch - L.gap);
	L.stats          = TileRect(L.body_x + grid_w + L.panel_gap, L.body_y, L.stats_w, 7 * L.pitch - L.gap);
	return true;
}

// Display pixels per game pixel of the gump layer.
float Mui_paperdoll::game_scale() const {
	const float f = gwin->get_win()->get_ui_scale_factor(Image_window::UiLayerGumps);
	return f > 0.0f ? f : 1.0f;
}

// A window-pixel rectangle as game coordinates (the window's top left is (x, y)).
TileRect Mui_paperdoll::to_game_rect(const TileRect& rel) const {
	const float f  = game_scale();
	const int   x0 = x + int(std::floor(float(rel.x) / f));
	const int   y0 = y + int(std::floor(float(rel.y) / f));
	const int   x1 = x + int(std::ceil(float(rel.x + rel.w) / f));
	const int   y1 = y + int(std::ceil(float(rel.y + rel.h) / f));
	return TileRect(x0, y0, std::max(1, x1 - x0), std::max(1, y1 - y0));
}

/*
 *  The tile grid. The stock spots come from the paperdoll_slot rows (set 5); two spots on one cell
 *  share a tile; the extra ring tiles follow in the first free cells of the last row.
 */
std::vector<Mui_paperdoll::Tile> Mui_paperdoll::layout() const {
	std::vector<Tile> all;
	Actor*            npc = container ? container->as_actor() : nullptr;
	Plan              L;
	if (!npc || !plan(L)) {
		return all;
	}
	std::map<std::pair<int, int>, size_t> used;
	int                                   last_row = 0;
	for (int spot = 0; spot < slot_spots; spot++) {
		const Paperdoll_slot_info* info = Gump_info::get_paperdoll_slot(spot);
		if (!info || !info->pos[Paperdoll_slot_info::set_grid].valid) {
			continue;
		}
		const int  col = std::clamp(info->pos[Paperdoll_slot_info::set_grid].x, 0, grid_cols - 1);
		const int  row = std::clamp(info->pos[Paperdoll_slot_info::set_grid].y, 0, 6);
		const auto it  = used.find({col, row});
		if (it != used.end()) {
			if (all[it->second].alt < 0) {
				all[it->second].alt = spot;    // The second spot of a shared tile.
			}
			continue;
		}
		Tile t;
		t.spot           = spot;
		t.col            = col;
		t.row            = row;
		used[{col, row}] = all.size();
		last_row         = std::max(last_row, row);
		all.push_back(t);
	}
	int col = 0;
	for (int i = 0; i < npc->extra_ring_count(); i++) {
		while (col < grid_cols && used.count({col, last_row}) != 0) {
			col++;
		}
		if (col >= grid_cols) {
			break;    // No room left in the row.
		}
		Tile t;
		t.ring                = i;
		t.col                 = col;
		t.row                 = last_row;
		used[{col, last_row}] = all.size();
		all.push_back(t);
		col++;
	}
	for (Tile& t : all) {
		t.srect = L.cell(t.col, t.row);
		t.rect  = to_game_rect(t.srect);
	}
	return all;
}

std::vector<Mui_paperdoll::Tile> Mui_paperdoll::tiles() const {
	return layout();
}

// The window's rectangle in game pixels, rounded up so the layer holds all of it.
TileRect Mui_paperdoll::get_rect() const {
	Plan L;
	if (!plan(L)) {
		return Paperdoll_gump::get_rect();
	}
	const float f = game_scale();
	return TileRect(x, y, std::max(1, int(std::ceil(float(L.w) / f))), std::max(1, int(std::ceil(float(L.h) / f))));
}

bool Mui_paperdoll::has_point(int sx, int sy) const {
	return get_rect().has_point(sx, sy);
}

TileRect Mui_paperdoll::get_dirty() {
	return get_rect();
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
	if (Game_object* obj = container->get_readied(Alias_spot(npc, tile.spot))) {
		return obj;
	}
	return tile.alt >= 0 ? container->get_readied(Alias_spot(npc, tile.alt)) : nullptr;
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
		case 4:
			part = Msg(0xF36, "Dexterity") + " " + std::to_string(npc->get_effective_prop(Actor::dexterity));
			break;
		case 5:
			part = Msg(0xF37, "Intelligence") + " " + std::to_string(npc->get_effective_prop(Actor::intelligence));
			break;
		case 6:
			part = Msg(0xF38, "Combat") + " " + std::to_string(npc->get_effective_prop(Actor::combat));
			break;
		default:
			break;
		}
		out += (out.empty() ? "" : "   ") + part;
	}
	return out;
}

bool Mui_paperdoll::glyph_from_shape(int spot) {
	return Glyph_shape(Glyph_key(spot)) != nullptr;
}

/*
 *  The stock buttons (stats, save, combat, combat stats or halo and mode) as a row of icon tiles at the foot of
 *  the stats panel, in window pixels. The skin draws their art there and on_button() maps a press there to the
 *  button, so the buttons themselves stay where the stock gump has them. The X of the title bar is the
 *  checkmark's.
 */
std::vector<Mui_paperdoll::Button_tile> Mui_paperdoll::button_tiles() const {
	std::vector<Button_tile> out;
	Plan                     L;
	if (!plan(L)) {
		return out;
	}

	const struct {
		const char*  id;
		Gump_button* btn;
	} all[] = {
			{ "stats",  heart_button},
            {  "disk",   disk_button},
            {"combat", combat_button},
			{"cstats", cstats_button},
            {  "halo",   halo_button},
            { "cmode",  cmode_button}
    };

	int n = 0;
	for (const auto& b : all) {
		n += b.btn ? 1 : 0;
	}
	if (n == 0) {
		return out;
	}
	const int padS = L.px(10);
	const int gapb = L.px(6);
	const int size = std::min(L.px(ref_tile * 0.8f), (L.stats.w - 2 * padS - (n - 1) * gapb) / n);
	const int rw   = n * size + (n - 1) * gapb;
	const int x0   = L.stats.x + (L.stats.w - rw) / 2;
	const int y0   = L.stats.y + L.stats.h - padS - size;
	int       i    = 0;
	for (const auto& b : all) {
		if (b.btn) {
			Button_tile t;
			t.id    = b.id;
			t.btn   = b.btn;
			t.srect = TileRect(x0 + i * (size + gapb), y0, size, size);
			t.rect  = to_game_rect(t.srect);
			out.push_back(t);
			i++;
		}
	}
	return out;
}

void Mui_paperdoll::place_buttons() {
	Plan L;
	if (!plan(L)) {
		return;
	}
	Mui_frame_rects fr = Mui_window::frame_layout(*L.theme, L.ps, TileRect(0, 0, L.w, L.h), 0);
	close_game         = to_game_rect(fr.close);
}

Gump_button* Mui_paperdoll::on_button(int mx, int my) {
	place_buttons();
	if (close_game.has_point(mx, my)) {
		return checkmark();
	}
	for (const Button_tile& t : button_tiles()) {
		if (t.rect.has_point(mx, my)) {
			return t.btn;
		}
	}
	return nullptr;
}

/*
 *  A point on the plate (game coordinates) as the point of the stock paperdoll's coordinates that shows the
 *  same place on the doll, so the stock picking and dropping code works on the scaled picture. False when the
 *  point is not on the plate or no doll has been drawn yet.
 */
bool Mui_paperdoll::doll_point(int mx, int my, int& sx, int& sy) const {
	Plan L;
	if (doll_k_ <= 0 || !plan(L)) {
		return false;
	}
	const float f  = game_scale();
	const int   rx = int((float(mx - x) + 0.5f) * f);
	const int   ry = int((float(my - y) + 0.5f) * f);
	if (!L.plate.has_point(rx, ry)) {
		return false;
	}
	const int u = int(std::floor(float(rx - doll_ox_) / float(doll_k_)));
	const int v = int(std::floor(float(ry - doll_oy_) / float(doll_k_)));
	// The scratch picture is the object area with a margin of 8 and 5 pixels (see paint_skin).
	sx = x + object_area.x + u - 8;
	sy = y + object_area.y + v - 5;
	return true;
}

/*
 *  Picking up: the item of a tile (the tile's centre stands in for where the doll draws it), or the item the
 *  doll shows at the point. An empty tile, or one that only shows what another spot holds, finds nothing; the
 *  press still names the tile on the plate.
 */
Game_object* Mui_paperdoll::find_object(int mx, int my) {
	const std::vector<Tile> all = layout();
	if (const Tile* t = tile_at(all, mx, my)) {
		focus_id_ = tile_id(*t);
		if (t->spot >= 0 && Alias_spot(container->as_actor(), t->spot) != t->spot && t->alt < 0) {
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
	int sx = 0;
	int sy = 0;
	if (doll_point(mx, my, sx, sy)) {
		return Paperdoll_gump::find_object(sx, sy);
	}
	return nullptr;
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

// The spot of a tile that takes the item (the tile's own, else its second one); -1 if neither.
int Mui_paperdoll::spot_for(const Tile& tile, Game_object* obj) const {
	Actor* npc = container->as_actor();
	if (npc->fits_in_spot(obj, alias_spot(tile.spot))) {
		return tile.spot;
	}
	if (tile.alt >= 0 && npc->fits_in_spot(obj, alias_spot(tile.alt))) {
		return tile.alt;
	}
	return -1;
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
		if (t.ring >= 0 ? !npc->can_wear_extra_ring(obj, t.ring) : spot_for(t, obj) < 0) {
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
		// If it cannot be tagged (e.g. combined away) it stays in the pack.
		npc->wear_extra_ring(obj, tile.ring);
		return true;
	}
	const int spot = spot_for(tile, obj);
	return container->add_readied(obj, spot >= 0 ? spot : tile.spot);
}

/*
 *  Drop an item. On the plate it is Paperdoll_gump::add (the closest free spot of the doll); anywhere else in
 *  the window it goes to a container under it, else to the closest free tile that takes it (two-handed,
 *  two-fingered and the other fit rules are add_readied's), else into the pack, else it is refused.
 */
bool Mui_paperdoll::add(Game_object* obj, int mx, int my, int sx, int sy, bool dont_check, bool combine) {
	const std::vector<Tile> all = layout();
	int                     dx  = 0;
	int                     dy  = 0;
	if (all.empty() || tile_at(all, mx, my) == nullptr) {
		if (all.empty() || doll_point(mx, my, dx, dy)) {
			const bool ok = Paperdoll_gump::add(obj, dx, dy, sx, sy, dont_check, combine);
			if (ok) {
				gwin->set_all_dirty();
			}
			return ok;
		}
	}
	do {
		const Tile*  at   = tile_at(all, mx, my);
		Game_object* cont = at && !(at->spot >= 0 && alias_spot(at->spot) != at->spot && at->alt < 0) ? tile_item(*at) : nullptr;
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

/*
 *  The place. Saved for each display size, as the conversation window's is: the key ends in the display
 *  size, the value is "x,y" in display pixels from the top left. Reading never creates the key; it is
 *  written when a drag ends. With none saved the window opens in the middle, a little apart from the others.
 */
std::string Mui_paperdoll::position_key() const {
	Image_window* iwin = gwin->get_win();
	return "config/gameplay/paperdoll/pos_" + std::to_string(iwin->get_display_width()) + "x"
		   + std::to_string(iwin->get_display_height());
}

bool Mui_paperdoll::saved_position(int& px, int& py) const {
	std::string v;
	config->value(position_key(), v, "");
	return std::sscanf(v.c_str(), "%d,%d", &px, &py) == 2;
}

void Mui_paperdoll::save_position() const {
	int px = 0;
	int py = 0;
	if (display_pos(px, py)) {
		config->set(position_key(), std::to_string(px) + "," + std::to_string(py), true);
	}
}

bool Mui_paperdoll::display_pos(int& px, int& py) const {
	Plan L;
	if (!plan(L)) {
		return false;
	}
	Image_window* iwin = gwin->get_win();
	const float   f    = game_scale();
	TileRect      r    = get_rect();
	r.enlarge(4);    // The layer's margin (Gump_manager).
	int csx = 0;
	int csy = 0;
	iwin->game_to_screen(r.x + r.w / 2, r.y + r.h / 2, false, csx, csy);
	px = int(std::lround(float(csx) - float(r.w) * f / 2.0f + 4.0f * f));
	py = int(std::lround(float(csy) - float(r.h) * f / 2.0f + 4.0f * f));
	return true;
}

// Move by display pixels (rounded to game pixels), without saving. A game pixel of the gump's place moves the
// window by the game area's scale on the display, which need not be the gump layer's own scale.
static void Shift_display(Mui_paperdoll* g, int dx, int dy) {
	Image_window* iwin = Game_window::get_instance()->get_win();
	int           ax   = 0;
	int           ay   = 0;
	int           bx   = 0;
	int           by   = 0;
	iwin->game_to_screen(0, 0, false, ax, ay);
	iwin->game_to_screen(1000, 1000, false, bx, by);
	const float sx = std::max(0.01f, float(bx - ax) / 1000.0f);
	const float sy = std::max(0.01f, float(by - ay) / 1000.0f);
	const int   gx = int(std::lround(float(dx) / sx));
	const int   gy = int(std::lround(float(dy) / sy));
	if (gx != 0 || gy != 0) {
		g->set_pos(g->get_x() + gx, g->get_y() + gy);
	}
}

void Mui_paperdoll::initial_position() {
	Plan L;
	int  px = 0;
	int  py = 0;
	if (!plan(L) || !display_pos(px, py)) {
		return;
	}
	Image_window* iwin = gwin->get_win();
	int           wx   = 0;
	int           wy   = 0;
	if (!saved_position(wx, wy)) {
		const int stagger = L.px(28) * (container->as_actor()->get_npc_num() % 4);
		wx                = (iwin->get_display_width() - L.w) / 2 + stagger;
		wy                = (iwin->get_display_height() - L.h) / 2 + stagger;
	}
	Shift_display(this, wx - px, wy - py);
	keep_on_screen();
}

// Keep the whole window on the display (after a drag, or when the display or the Menu size changes).
void Mui_paperdoll::keep_on_screen() {
	Plan L;
	int  px = 0;
	int  py = 0;
	if (!plan(L) || !display_pos(px, py)) {
		return;
	}
	Image_window* iwin = gwin->get_win();
	const int     tx   = std::clamp(px, 0, std::max(0, iwin->get_display_width() - L.w));
	const int     ty   = std::clamp(py, 0, std::max(0, iwin->get_display_height() - L.h));
	if (tx != px || ty != py) {
		Shift_display(this, tx - px, ty - py);
		gwin->set_all_dirty();
	}
}

void Mui_paperdoll::move_by_display(int dx, int dy) {
	Shift_display(this, dx, dy);
	keep_on_screen();
	save_position();
	gwin->set_all_dirty();
}

// Once a drag ends, the place is kept on the display and saved.
void Mui_paperdoll::update_gump() {
	if (gwin->get_dragging_gump() == this) {
		drag_seen_ = true;
		return;
	}
	keep_on_screen();
	if (drag_seen_) {
		drag_seen_ = false;
		save_position();
	}
}

/*
 *  The game layer: only the stock buttons (the doll, the plate and every tile are painted by the skin).
 */
void Mui_paperdoll::paint() {
	if (!skin_pass) {
		Paperdoll_gump::paint();
		return;
	}
	themed = true;    // The skin draws everything, the buttons too.
	place_buttons();
}

namespace {
	// A filled ellipse, scanline by scanline.
	void Ellipse(Mui_painter& p, int cx, int cy, int rx, int ry, uint8 c) {
		for (int dy = -ry; dy <= ry; dy++) {
			const double t    = double(dy) / double(std::max(1, ry));
			const int    half = int(std::lround(double(rx) * std::sqrt(std::max(0.0, 1.0 - t * t))));
			p.hline(cx - half, cy + dy, 2 * half + 1, c);
		}
	}

	// Is (px, py) inside the rounded rectangle (corner radius r)?
	bool Inside_round(int px, int py, const TileRect& r, int rad) {
		if (rad <= 0) {
			return true;
		}
		const int cx = px < r.x + rad ? r.x + rad : (px >= r.x + r.w - rad ? r.x + r.w - rad - 1 : px);
		const int cy = py < r.y + rad ? r.y + rad : (py >= r.y + r.h - rad ? r.y + r.h - rad - 1 : py);
		const int dx = px - cx;
		const int dy = py - cy;
		return dx * dx + dy * dy <= rad * rad;
	}

	// The plate: a dark base with a soft glow behind the doll (dithered between blended palette entries).
	void Paint_plate(Mui_painter& bp, const Mui_theme& th, const TileRect& pr, int rad, int glow_cx, int glow_cy) {
		Image_buffer8* buf = bp.get_buf();
		const uint8    c0  = th.colour(Mui_colour::plate);
		const uint8    c1  = th.colour(Mui_colour::plate_glow);
		constexpr int  n   = 6;
		uint8          lv[n + 1];
		for (int i = 0; i <= n; i++) {
			lv[i] = Mui_theme::blend_index(c0, c1, i, n);
		}
		const float    R    = 0.62f * float(std::max(pr.w, pr.h));
		const TileRect clip = bp.get_clip().intersect(pr);
		for (int yy = clip.y; yy < clip.y + clip.h; yy++) {
			for (int xx = clip.x; xx < clip.x + clip.w; xx++) {
				if (!Inside_round(xx, yy, pr, rad)) {
					continue;
				}
				const float dx    = float(xx - glow_cx) / R;
				const float dy    = float(yy - glow_cy) / (R * 0.92f);
				const float d     = std::sqrt(dx * dx + dy * dy);
				int         level = 0;
				if (d < 1.0f) {
					const float t  = (1.0f - d) * (1.0f - d) * float(n);
					const int   lo = int(t);
					const float fr = t - float(lo);
					level          = lo + ((fr * 16.0f > float(bayer[yy & 3][xx & 3]) + 0.5f) ? 1 : 0);
				}
				buf->put_pixel8(lv[std::min(level, n)], xx, yy);
			}
		}
	}
}    // namespace

/*
 *  The skin pass: the whole window. Frame, plate, wells and the stats panel go to the panel layer (they fade
 *  with the Menu opacity); the doll, item art, pictograms, text, bars and the focus ring to the main layer.
 */
void Mui_paperdoll::paint_skin(Gump_skin& skin) {
	Plan L;
	if (!plan(L) || !container) {
		return;
	}
	const Mui_theme& th    = skin.theme();
	const bool       bevel = th.bevelled();
	const TileRect   at    = skin.to_skin(TileRect(x, y, 1, 1));
	const int        ox    = at.x;
	const int        oy    = at.y;
	auto             abs   = [&](TileRect r) {
        r.x += ox;
        r.y += oy;
        return r;
	};
	Image_buffer8*        mb = skin.painter().get_buf();
	Mui_painter           p(mb, th, L.ps);
	Mui_painter           pt(mb, th, L.ts);
	Mui_painter           bp(skin.base_buffer(), th, L.ps);
	const Mui_frame_rects fr = Mui_window::frame_layout(th, L.ps, TileRect(ox, oy, L.w, L.h), 0);
	last_frame               = std::make_unique<Mui_frame_rects>(fr);
	last_frame->scale        = L.ts;
	Actor*      npc          = container->as_actor();
	const int   rad          = bevel ? 0 : L.px(th.metrics.radius);
	const uint8 c_well       = th.colour(Mui_colour::well);
	const uint8 c_dark       = th.colour(Mui_colour::frame_dark);
	const uint8 c_frame      = th.colour(Mui_colour::frame);
	const uint8 c_text       = th.colour(Mui_colour::text);
	const uint8 c_dim        = th.colour(Mui_colour::text_dim);
	const uint8 c_panel      = th.colour(Mui_colour::panel);
	const uint8 c_plate      = th.colour(Mui_colour::plate);
	const uint8 c_bracket    = th.colour(Mui_colour::bracket);
	const uint8 c_rim        = th.colour(Mui_colour::rim);
	const uint8 c_glyph      = th.colour(Mui_colour::glyph);
	// ----- The doll, 1:1, in a scratch picture (the object area and a margin), and where the body stands.
	constexpr int  mx0 = 8;
	constexpr int  my0 = 5;
	const TileRect oa  = object_area;
	Image_buffer8  doll{unsigned(oa.w + 2 * mx0), unsigned(oa.h + 2 * my0)};
	Image_buffer8  body{unsigned(oa.w + 2 * mx0), unsigned(oa.h + 2 * my0)};
	{
		const int sx = x;
		const int sy = y;
		x            = mx0 - oa.x;    // The stock painting puts the object area at (x, y) + its offset.
		y            = my0 - oa.y;
		TileRect box = oa;
		box.shift(x, y);
		doll.clear_clip();
		doll.fill8(255);
		body.clear_clip();
		body.fill8(255);
		Image_buffer8* prev = gwin->push_render_target(&doll);
		paint_doll(box);
		gwin->pop_render_target(prev);
		prev = gwin->push_render_target(&body);
		paint_body(box, doll_info());
		gwin->pop_render_target(prev);
		x = sx;
		y = sy;
	}
	int bx0 = int(body.get_width());
	int by0 = int(body.get_height());
	int bx1 = 0;
	int by1 = 0;
	for (int v = 0; v < int(body.get_height()); v++) {
		for (int u = 0; u < int(body.get_width()); u++) {
			if (body.get_pixel8(u, v) != 255) {
				bx0 = std::min(bx0, u);
				bx1 = std::max(bx1, u + 1);
				by0 = std::min(by0, v);
				by1 = std::max(by1, v + 1);
			}
		}
	}
	if (bx1 <= bx0 || by1 <= by0) {
		bx0 = mx0;
		bx1 = mx0 + 58;
		by0 = my0;
		by1 = my0 + 81;
	}
	// The whole picture (head, weapons, cloak) decides the size: a whole multiple of the game pixel, as large as
	// the plate takes it with room for the caption at the top and the shadow at the foot.
	int ax0 = bx0;
	int ax1 = bx1;
	int ay0 = by0;
	int ay1 = by1;
	for (int v = 0; v < int(doll.get_height()); v++) {
		for (int u = 0; u < int(doll.get_width()); u++) {
			if (doll.get_pixel8(u, v) != 255) {
				ax0 = std::min(ax0, u);
				ax1 = std::max(ax1, u + 1);
				ay0 = std::min(ay0, v);
				ay1 = std::max(ay1, v + 1);
			}
		}
	}
	const float room_h = 0.95f * float(L.plate.h);
	const float room_w = 0.94f * float(L.plate.w);
	const int   k      = std::max(1, int(std::floor(std::min(room_w / float(ax1 - ax0), room_h / float(ay1 - ay0)))));
	doll_k_            = k;
	// The body is centred; the picture's foot stands near the plate's foot.
	doll_ox_ = L.plate.x + L.plate.w / 2 - ((bx0 + bx1) * k) / 2;
	doll_ox_ = std::clamp(doll_ox_, L.plate.x + 2 - ax0 * k, L.plate.x + L.plate.w - 2 - ax1 * k);
	doll_oy_ = L.plate.y + L.plate.h - std::max(2, (L.plate.h - (ay1 - ay0) * k) / 3) - std::max(by1, ay1) * k;
	// ----- Panel layer: frame, plate, wells, stats panel.
	Mui_window::paint_chrome(bp, fr, abs(TileRect(L.fb, L.fb + L.title_h, L.w - 2 * L.fb, L.h - 2 * L.fb - L.title_h)), bevel);
	const TileRect pr = abs(L.plate);
	if (Shape_frame* art = Glyph_shape(Paperdoll_glyph::plate)) {
		bp.blit_shape(art, pr, false);
	} else {
		Paint_plate(bp, th, pr, rad, pr.x + pr.w / 2, pr.y + int(0.45f * float(pr.h)));
		// Floor shadow under the feet.
		const int   cx   = ox + doll_ox_ + ((bx0 + bx1) * k) / 2;
		const int   cy   = oy + doll_oy_ + by1 * k - k;
		const int   rx   = ((bx1 - bx0) * k) * 6 / 10;
		const int   ry   = std::max(2, L.plate.h / 26);
		const uint8 dark = th.colour(Mui_colour::backdrop);
		bp.push_clip(pr);
		Ellipse(bp, cx, cy, rx * 12 / 10, ry * 12 / 10, Mui_theme::blend_index(c_plate, dark, 1, 3));
		Ellipse(bp, cx, cy, rx, ry, Mui_theme::blend_index(c_plate, dark, 3, 5));
		bp.pop_clip();
	}
	if (bevel) {
		bp.bevel(pr, std::max(1, L.px(2)), c_dark, th.colour(Mui_colour::frame_light));
	} else {
		bp.rounded_frame(pr, rad, std::max(1, L.px(1)), c_frame);
	}
	const std::vector<Tile> all = layout();
	// Faint lines from the side tiles to the part of the body they stand for.
	{
		const uint8 lc = Mui_theme::blend_index(c_plate, c_rim, 1, 4);
		bp.push_clip(pr);
		for (const Tile& t : all) {
			float fx = 0;
			float fy = 0;
			if (t.spot < 0 || (t.col != 0 && t.col != grid_cols - 1) || t.row > 5 || !Anchor_of(t.spot, fx, fy)) {
				continue;
			}
			const TileRect c  = abs(t.srect);
			const int      sx = t.col == 0 ? c.x + c.w : c.x;
			const int      sy = c.y + c.h / 2;
			const int      ax = ox + doll_ox_ + int((float(bx0) + fx * float(bx1 - bx0)) * float(k));
			const int      ay = oy + doll_oy_ + int((float(by0) + fy * float(by1 - by0)) * float(k));
			bp.line(sx, sy, ax, ay, std::max(1, L.px(1)), lc);
		}
		bp.pop_clip();
	}
	// The stats panel's ground.
	const TileRect sp = abs(L.stats);
	if (bevel) {
		bp.fill_rect(sp, th.colour(Mui_colour::panel_alt));
		bp.bevel(sp, std::max(1, L.px(2)), c_dark, th.colour(Mui_colour::frame_light));
	} else {
		bp.rounded_fill(sp, rad, c_panel);
		bp.rounded_frame(sp, rad, std::max(1, L.px(1)), c_frame);
	}
	// The tiles: a recessed well with corner brackets; the ring cells the ring slot count leaves out are hatched.
	{
		int           last_row = 0;
		std::set<int> cols;
		for (const Tile& t : all) {
			last_row = std::max(last_row, t.row);
		}
		for (const Tile& t : all) {
			if (t.row == last_row) {
				cols.insert(t.col);
			}
		}
		const int trad  = bevel ? 0 : L.px(4);
		const int thick = std::max(1, L.px(2));
		const int len   = std::max(3, L.tile / 4);
		for (int c = 0; c < grid_cols; c++) {
			if (cols.count(c) != 0) {
				continue;
			}
			const TileRect cell = abs(L.cell(c, last_row));
			bp.rounded_fill(cell, trad, c_plate);
			bp.rounded_frame(cell, trad, 1, c_frame);
			bp.push_clip(cell);
			const int step = std::max(3, L.px(7));
			for (int d = -cell.h; d < cell.w; d += step) {
				bp.line(cell.x + d, cell.y + cell.h, cell.x + d + cell.h, cell.y, 1, c_frame);
			}
			bp.pop_clip();
		}
		for (const Tile& t : all) {
			const TileRect cell   = abs(t.srect);
			const bool     shared = t.spot >= 0 && t.alt < 0 && Alias_spot(npc, t.spot) != t.spot;
			bp.rounded_fill(cell, trad, shared ? c_dark : c_well);
			// The recess: a darker top and left edge.
			bp.hline(cell.x + trad, cell.y, cell.w - 2 * trad, c_dark);
			bp.vline(cell.x, cell.y + trad, cell.h - 2 * trad, c_dark);
			const TileRect b = cell;
			// Corner brackets.
			bp.fill_rect(TileRect(b.x, b.y, len, thick), c_bracket);
			bp.fill_rect(TileRect(b.x, b.y, thick, len), c_bracket);
			bp.fill_rect(TileRect(b.x + b.w - len, b.y, len, thick), c_bracket);
			bp.fill_rect(TileRect(b.x + b.w - thick, b.y, thick, len), c_bracket);
			bp.fill_rect(TileRect(b.x, b.y + b.h - thick, len, thick), c_bracket);
			bp.fill_rect(TileRect(b.x, b.y + b.h - len, thick, len), c_bracket);
			bp.fill_rect(TileRect(b.x + b.w - len, b.y + b.h - thick, len, thick), c_bracket);
			bp.fill_rect(TileRect(b.x + b.w - thick, b.y + b.h - len, thick, len), c_bracket);
		}
	}
	// ----- Main layer: the title, the X.
	std::string name = npc ? npc->get_npc_name() : std::string();
	if (name.empty() && npc) {
		name = npc->get_name();
	}
	Mui_window::paint_title_text(pt, fr, name, Mui_font_role::title);
	{
		Mui_button close_x("mui.close", "", Mui_button::Style::flat);
		close_x.has_icon         = true;
		close_x.icon             = Mui_icon::close;
		close_x.surface_override = bevel ? c_frame : th.colour(Mui_colour::window);
		close_x.flat_ink         = bevel ? Mui_colour::title_text : Mui_colour::text;
		close_x.rect             = fr.close;
		close_x.paint(p);
		close_game = skin.to_game(fr.close);
	}
	// The doll: a rim light round its outline, then the art, each pixel of the picture a k x k block. Rows are
	// painted as runs of one colour.
	{
		struct Run {
			int   x, y, w;
			uint8 c;
		};

		std::vector<Run> runs;
		for (int v = 0; v < int(doll.get_height()); v++) {
			int u = 0;
			while (u < int(doll.get_width())) {
				const uint8 c = doll.get_pixel8(u, v);
				if (c == 255) {
					u++;
					continue;
				}
				int e = u + 1;
				while (e < int(doll.get_width()) && doll.get_pixel8(e, v) == c) {
					e++;
				}
				runs.push_back({u, v, e - u, c});
				u = e;
			}
		}
		const TileRect clip(pr.x + 1, pr.y + 1, pr.w - 2, pr.h - 2);
		p.push_clip(clip);
		const int r   = std::max(1, L.px(1.5f));
		const int dx0 = ox + doll_ox_;
		const int dy0 = oy + doll_oy_;
		for (const Run& rn : runs) {
			p.fill_rect(TileRect(dx0 + rn.x * k - r, dy0 + rn.y * k - r, rn.w * k + 2 * r, k + 2 * r), c_rim);
		}
		for (const Run& rn : runs) {
			p.fill_rect(TileRect(dx0 + rn.x * k, dy0 + rn.y * k, rn.w * k, k), rn.c);
		}
		p.pop_clip();
	}
	// Tile contents: the item, or the pictogram of an empty slot; the focus ring.
	const int inset = std::max(2, L.tile / 8);
	for (const Tile& t : all) {
		const TileRect cell = abs(t.srect);
		if (Game_object* obj = tile_item(t)) {
			if (Shape_frame* sf = obj->get_shape()) {
				Blit_whole(p, sf, TileRect(cell.x + inset, cell.y + inset, cell.w - 2 * inset, cell.h - 2 * inset));
			}
		} else {
			int            key = t.ring >= 0 ? Paperdoll_glyph::ring : Glyph_key(t.spot);
			const int      g   = L.tile * 56 / 100;
			const TileRect gr(cell.x + (cell.w - g) / 2, cell.y + (cell.h - g) / 2, g, g);
			if (Shape_frame* sf = Glyph_shape(key)) {
				Blit_whole(p, sf, TileRect(cell.x + inset, cell.y + inset, cell.w - 2 * inset, cell.h - 2 * inset));
			} else {
				Draw_strokes(p, Glyph_strokes(key), gr, std::max(1, L.px(1.6f)), c_glyph);
			}
		}
		if (tile_id(t) == focus_id_) {
			p.focus_ring(cell, rad);
		}
	}
	// The focused tile's name on the plate (not on the smallest displays, where it would cover the doll).
	for (const Tile& t : all) {
		if (tile_id(t) != focus_id_ || L.ps < 0.5f) {
			continue;
		}
		Game_object*      obj = tile_item(t);
		const std::string cap = tile_label(t) + (obj ? ": " + obj->get_name() : "");
		const int         m   = L.px(6);
		const int         w   = std::min(pr.w - 2 * m, pt.text_width(cap, Mui_font_role::small) + 2 * m);
		const int         h   = pt.line_height(Mui_font_role::small) + L.px(4);
		const TileRect    chip(pr.x + m, pr.y + m, w, h);
		p.rounded_fill(chip, rad, c_panel);
		p.rounded_frame(chip, rad, 1, c_frame);
		pt.text_in_idx(
				cap, TileRect(chip.x + m / 2, chip.y, chip.w - m, chip.h), Mui_font_role::small, c_text, c_panel, Mui_align::left);
		break;
	}
	// ----- The stats panel: vitals with bars, then the character's numbers, the buttons' room below.
	{
		const int padS = L.px(10);
		const int mrg  = padS;
		const int lh_s = pt.line_height(Mui_font_role::small);
		// On the smallest displays the rows use the small role and the headings go.
		const bool          compact = L.ps < 0.5f;
		const Mui_font_role rrole   = compact ? Mui_font_role::small : Mui_font_role::body;
		const int           lh_b    = pt.line_height(rrole);
		const int           inner   = sp.w - 2 * mrg;
		int                 yy      = sp.y + padS;
		const uint8         ground  = bevel ? th.colour(Mui_colour::panel_alt) : c_panel;
		auto                label   = [&](const std::string& s, uint8 fg) {
            pt.text_in_idx(s, TileRect(sp.x + mrg, yy, inner, lh_s), Mui_font_role::small, fg, ground, Mui_align::left);
            yy += lh_s + L.px(4);
		};
		auto row = [&](const std::string& l, const std::string& v, uint8 lc, uint8 vc) {
			const int vw = std::min(inner, pt.text_width(v, rrole));
			pt.text_in_idx(
					l, TileRect(sp.x + mrg, yy, std::max(1, inner - vw - L.px(4)), lh_b), rrole, lc, ground, Mui_align::left);
			pt.text_in_idx(v, TileRect(sp.x + mrg + inner - vw, yy, vw, lh_b), rrole, vc, ground, Mui_align::right);
		};
		auto bar = [&](const std::string& l, int cur, int mx, Mui_colour fill) {
			row(l, std::to_string(cur) + "/" + std::to_string(mx), c_text, c_text);
			yy += lh_b + (compact ? 1 : L.px(3));
			const int      bh = std::max(2, L.px(6));
			const TileRect tr(sp.x + mrg, yy, inner, bh);
			p.rounded_fill(tr, bh / 2, c_dark);
			const int fw = mx > 0 ? std::clamp(inner * cur / mx, 0, inner) : 0;
			if (fw > 0) {
				p.rounded_fill(TileRect(tr.x, tr.y, std::max(fw, bh), bh), bh / 2, th.colour(fill));
			}
			yy += bh + (compact ? 2 : L.px(8));
		};
		if (!compact) {
			label(Msg(0xF32, "Vitals"), c_dim);
		}
		bar(Msg(0xF34, "Health"), npc->get_property(Actor::health), npc->get_property(Actor::strength), Mui_colour::success);
		bar(Msg(0xF35, "Mana"), npc->get_property(Actor::mana), npc->get_property(Actor::magic), Mui_colour::accent);
		if (!compact) {
			p.hline(sp.x + mrg, yy, inner, c_frame);
			yy += L.px(8);
			label(Msg(0xF33, "Character"), c_dim);
		}
		// The buttons' row is at the foot (place_buttons); keep above it.
		const std::vector<Button_tile> btns    = button_tiles();
		int                            floor_y = sp.y + sp.h - padS;
		for (const Button_tile& bt : btns) {
			const TileRect cell = abs(bt.srect);
			floor_y             = std::min(floor_y, cell.y - L.px(6));
			const int trad      = bevel ? 0 : L.px(4);
			p.rounded_fill(cell, trad, c_well);
			p.rounded_frame(cell, trad, 1, c_frame);
			const int     fr_n = bt.btn->get_framenum() + (bt.btn->is_pushed() ? 1 : 0);
			const ShapeID sid(bt.btn->get_shapenum(), fr_n, bt.btn->get_shapefile());
			const int     in = std::max(2, cell.w / 8);
			Blit_whole(p, sid.get_shape(), TileRect(cell.x + in, cell.y + in, cell.w - 2 * in, cell.h - 2 * in));
			if (focus_id_ == bt.id) {
				p.focus_ring(cell, trad);
			}
		}
		const int rh = std::max(lh_b, std::min(lh_b + L.px(7), (floor_y - yy) / 7));
		for (const int field : Gump_info::get_paperdoll_stats_fields()) {
			if (yy + lh_b > floor_y + 1) {
				break;
			}
			std::string l;
			std::string v;
			switch (field) {
			case 0:
				l = Msg(0xF23, "Armour");
				v = std::to_string(npc->get_armor_points());
				break;
			case 1:
				l = Msg(0xF24, "Weight");
				v = std::to_string(npc->get_weight() / 10) + "/" + std::to_string(npc->get_max_weight());
				break;
			case 2:
				l = Msg(0xF25, "Strength");
				v = std::to_string(npc->get_effective_prop(Actor::strength));
				break;
			case 3: {
				const int mode = std::clamp(static_cast<int>(npc->get_attack_mode()), 0, 9);
				l              = Msg(0xF26, "Mode");
				v              = Msg(0xF28 + mode, mode_names[mode]);
				break;
			}
			case 4:
				l = Msg(0xF36, "Dexterity");
				v = std::to_string(npc->get_effective_prop(Actor::dexterity));
				break;
			case 5:
				l = Msg(0xF37, "Intelligence");
				v = std::to_string(npc->get_effective_prop(Actor::intelligence));
				break;
			case 6:
				l = Msg(0xF38, "Combat");
				v = std::to_string(npc->get_effective_prop(Actor::combat));
				break;
			default:
				continue;
			}
			row(l, v, c_dim, c_text);
			yy += rh;
		}
	}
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

	for (const Button_tile& b : button_tiles()) {
		out.push_back({b.id, b.rect});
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
