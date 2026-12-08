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
#include "Mui_item_tip.h"

#include "Configuration.h"
#include "Gump.h"
#include "Gump_manager.h"
#include "Mui_font.h"
#include "Mui_painter.h"
#include "Mui_router.h"
#include "Mui_theme.h"
#include "Mui_window.h"
#include "actors.h"
#include "armorinf.h"
#include "codexlog.h"
#include "contain.h"
#include "gamewin.h"
#include "ibuf8.h"
#include "imagewin.h"
#include "item_tip.h"
#include "shapeid.h"
#include "weaponinf.h"

#include <algorithm>

namespace {
	bool     is_enabled = false;
	unsigned delay_ms   = 400;
	// The pointer rests: where, and when to show.
	bool     pending = false;
	int      pend_gx = 0, pend_gy = 0, pend_dx = 0, pend_dy = 0;
	unsigned due = 0;
	// The layer showing, or -1.
	int         layer = -1;
	std::string shown;

	std::string msg(int id, const char* english) {
		return Mui_window::message_or(id, english);
	}

	// The thing under a game point: an object in a window or in the world, as a click would name it.
	Game_object* object_at(int x, int y) {
		Game_window*  gwin = Game_window::get_instance();
		Gump_manager* gm   = gwin->get_gump_man();
		Gump*         g    = gm->find_gump(x, y);
		if (g) {
			int gx = 0;
			int gy = 0;
			gm->map_game_to_gump(g, x, y, gx, gy);
			Game_object* obj = g->find_object(gx, gy);
			return obj ? obj : static_cast<Game_object*>(g->get_cont_or_actor(gx, gy));
		}
		return gwin->find_object(x, y);
	}

	// The first line of the codex's text for an item or creature, empty when it has no visible entry.
	std::string lore_for(Game_object* obj) {
		if (!Codex_log::active()) {
			return {};
		}
		Codex_log&         log   = Codex_log::get_instance();
		const Codex_entry* entry = obj->as_actor()
										   ? log.get_defs().find_monster(obj->get_shapenum())
										   : log.get_defs().find_book(obj->get_shapenum(), obj->get_framenum(), obj->get_quality());
		if (!entry) {
			return {};
		}
		std::vector<const std::string*> texts;
		if (!entry->resolve(log.world(), &texts) || texts.empty()) {
			return {};
		}
		const std::string& line = *texts.front();
		return obj->as_actor() ? msg(0x12E9, "Bestiary:") + " " + line : line;
	}

	std::vector<std::string> lines_for(Game_object* obj) {
		Item_tip_facts facts;
		if (!obj) {
			return {};
		}
		facts.name = obj->get_name();
		if (!obj->as_actor()) {
			facts.weight_tenths   = obj->get_weight();
			const Shape_info& inf = obj->get_info();
			if (const Weapon_info* w = inf.get_weapon_info()) {
				facts.damage = w->get_damage();
			}
			if (const Armor_info* a = inf.get_armor_info()) {
				facts.armour = a->get_prot();
			}
		}
		facts.lore = lore_for(obj);
		Item_tip_words words;
		words.weight = msg(0x12E1, "Weight %1");
		words.damage = msg(0x12E2, "Damage %1");
		words.armour = msg(0x12E3, "Armour %1");
		return item_tip_lines(facts, words);
	}

	void drop_layer() {
		if (layer >= 0) {
			Game_window::get_instance()->get_win()->destroy_layer(layer);
			layer = -1;
		}
		shown.clear();
	}

	// Measure the lines, make a layer of exactly that size at the pointer and paint it.
	bool show(const std::vector<std::string>& lines, int dx, int dy) {
		if (lines.empty()) {
			return false;
		}
		Image_window* w  = Game_window::get_instance()->get_win();
		const int     dw = w->get_display_width();
		const int     dh = w->get_display_height();
		if (dw <= 0 || dh <= 0) {
			return false;
		}
		auto theme = Mui_theme::load(Mui::window_style("inventory"));
		if (!theme) {
			theme = Mui_theme::load("modern");
		}
		if (!theme) {
			return false;
		}
		const float scale = Mui_theme::ui_scale(dw, dh, Mui::menu_scale());
		// A scratch painter measures; the real layer is made once the size is known.
		const int                             pad  = std::max(2, int(theme->metrics.gap * scale));
		const int                             maxw = std::min(dw / 2, std::max(64, int(280 * scale)));
		int                                   tw   = 0;
		int                                   th   = 0;
		std::vector<std::vector<std::string>> wrapped;
		{
			Image_buffer8 scratch(8, 8);    // The painter needs a buffer to measure with; nothing is drawn in it.
			Mui_painter   p(&scratch, *theme, scale);
			for (size_t i = 0; i < lines.size(); i++) {
				const Mui_font_role role  = i == 0 ? Mui_font_role::body : Mui_font_role::small;
				auto                parts = p.font(role)->wrap(lines[i], maxw - 2 * pad);
				if (parts.empty()) {
					parts.push_back(lines[i]);
				}
				for (const auto& part : parts) {
					tw = std::max(tw, p.text_width(part, role));
					th += p.line_height(role);
				}
				wrapped.push_back(std::move(parts));
			}
		}
		const int bw = tw + 2 * pad;
		const int bh = th + 2 * pad;
		// Below and to the right of the pointer, kept on the screen.
		const int off = std::max(8, int(16 * scale));
		int       x   = dx + off;
		int       y   = dy + off;
		if (x + bw > dw) {
			x = std::max(0, dx - off - bw);
		}
		if (y + bh > dh) {
			y = std::max(0, dy - off - bh);
		}
		drop_layer();
		layer = w->create_layer("mui item tip", bw, bh, 255, 0, 1 << 19);
		if (layer < 0) {
			return false;
		}
		w->layer_set_ui_kind(layer, Image_window::UiLayerMenus);
		w->layer_set_dest(layer, x, y, bw, bh);
		auto* buf = static_cast<Image_buffer8*>(w->get_layer_ibuf(layer));
		buf->fill8(255);
		Mui_painter    p(buf, *theme, scale);
		const TileRect box(0, 0, bw, bh);
		p.fill_rect(box, p.col(Mui_colour::panel_alt));
		p.frame_rect(box, std::max(1, p.px(1)), p.col(Mui_colour::frame_light));
		int ty = pad;
		for (size_t i = 0; i < wrapped.size(); i++) {
			const Mui_font_role role = i == 0 ? Mui_font_role::body : Mui_font_role::small;
			const Mui_colour    ink
					= i == 0 ? Mui_colour::text
							 : (i + 1 == wrapped.size() && lines.size() > 2 && !lines.back().empty() ? Mui_colour::hint
																									 : Mui_colour::text_dim);
			for (const auto& part : wrapped[i]) {
				p.text_in_idx(
						part, TileRect(pad, ty, bw - 2 * pad, p.line_height(role)), role, p.col(ink), p.col(Mui_colour::panel_alt),
						Mui_align::left);
				ty += p.line_height(role);
			}
		}
		w->layer_set_visible(layer, true);
		w->layer_set_dirty(layer);
		shown.clear();
		for (const auto& l : lines) {
			shown += shown.empty() ? "" : "\n";
			shown += l;
		}
		return true;
	}
}    // namespace

namespace Item_tip {
	void refresh_config() {
		std::string yn;
		config->value("config/gameplay/tooltips/enabled", yn, "no");
		is_enabled = yn == "yes";
		int ms     = 400;
		config->value("config/gameplay/tooltips/delay", ms, 400);
		delay_ms = unsigned(std::clamp(ms, 100, 3000));
		if (!is_enabled) {
			hide();
		}
	}

	bool enabled() {
		return is_enabled && Mui::themed();
	}

	void on_motion(int gx, int gy, int dx, int dy) {
		if (!is_enabled) {
			return;
		}
		if (layer >= 0) {
			drop_layer();
		}
		pending = true;
		pend_gx = gx;
		pend_gy = gy;
		pend_dx = dx;
		pend_dy = dy;
		due     = SDL_GetTicks() + delay_ms;
	}

	void hide() {
		pending = false;
		drop_layer();
	}

	void poll(unsigned ticks) {
		if (!pending || ticks < due) {
			return;
		}
		pending = false;
		if (!enabled()) {
			return;
		}
		show(lines_at(pend_gx, pend_gy), pend_dx, pend_dy);
	}

	std::vector<std::string> lines_for_object(Game_object* obj) {
		return enabled() ? lines_for(obj) : std::vector<std::string>();
	}

	std::vector<std::string> lines_at(int gx, int gy) {
		if (!enabled()) {
			return {};
		}
		return lines_for(object_at(gx, gy));
	}

	bool show_now(int gx, int gy, int dx, int dy) {
		pending = false;
		if (!enabled()) {
			return false;
		}
		return show(lines_for(object_at(gx, gy)), dx, dy);
	}

	bool show_object_now(Game_object* obj, int dx, int dy) {
		pending = false;
		return enabled() && show(lines_for(obj), dx, dy);
	}

	bool visible() {
		return layer >= 0;
	}

	std::string shown_text() {
		return layer >= 0 ? shown : std::string();
	}
}    // namespace Item_tip
