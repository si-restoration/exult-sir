/*
 *  smoothzoom.cc - Smooth camera zoom.
 *
 *  Copyright (C) 2025  The Exult Team
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation; either version 2 of the License, or
 *  (at your option) any later version.
 *
 *  This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with this program; if not, write to the Free Software
 *  Foundation, Inc., 59 Temple Place - Suite 330, Boston, MA 02111-1307, USA.
 */
#ifdef HAVE_CONFIG_H
#	include <config.h>
#endif

#include "smoothzoom.h"

#include "Configuration.h"
#include "Gump_manager.h"
#include "actors.h"
#include "cheat.h"
#include "databuf.h"
#include "exult_constants.h"
#include "fnames.h"
#include "gamemap.h"
#include "gamewin.h"
#include "imagewin/imagewin.h"
#include "ucmachine.h"
#include "utils.h"

#include <algorithm>
#include <iostream>

using namespace Smooth_zoom_core;

namespace {
	constexpr uint32 c_look_ms = 250;    // how often the Avatar's region is looked up

	std::string Read_all(const char* name) {
		std::string out;
		if (is_system_path_defined("<PATCH>") && U7exists(name)) {
			IFileDataSource ds(name, false);
			if (ds.good()) {
				ds.read(out, ds.getSize());
			}
		}
		return out;
	}

	// a - b in tiles, the short way round the world.
	int Tile_delta(int a, int b) {
		int d = a - b;
		if (d > c_num_tiles / 2) {
			d -= c_num_tiles;
		} else if (d < -c_num_tiles / 2) {
			d += c_num_tiles;
		}
		return d;
	}
}    // namespace

Smooth_zoom& Smooth_zoom::get() {
	static Smooth_zoom instance;
	return instance;
}

void Smooth_zoom::refresh_config() {
	Smooth_zoom& z = get();
	if (z.state == State::on) {
		z.restore_base();
	}
	z.state = State::unknown;
	z.data  = Data();
}

void Smooth_zoom::init() {
	state     = State::off;
	bool want = false;
	config->value("config/video/smooth_zoom", want, false);
	if (!want) {
		return;
	}
	const std::string text = Read_all("<PATCH>/zoom_regions.txt");
	std::string       error;
	if (text.empty()) {
		return;
	}
	if (!Parse(text, data, &error)) {
		std::cerr << "smooth zoom: zoom_regions.txt " << error << ", zoom off" << std::endl;
		return;
	}
	if (data.empty()) {
		return;
	}
	Image_window* win = Game_window::get_instance()->get_win();
	base_w = set_w = win->get_game_width();
	base_h = set_h = win->get_game_height();
	cur_level = want_level = level_normal;
	cur_factor             = 1.0f;
	ease_ms                = 0;
	next_look              = 0;
	state                  = State::on;
}

bool Smooth_zoom::can_zoom() const {
	Image_window*                win  = Game_window::get_instance()->get_win();
	const Image_window::FillMode mode = win->get_fill_mode();
	return mode == Image_window::Fill || mode == Image_window::Fit || mode == Image_window::AspectCorrectFit;
}

bool Smooth_zoom::held() const {
	Game_window*        gwin = Game_window::get_instance();
	Usecode_machine*    uc   = gwin->get_usecode();
	const Gump_manager* gm   = gwin->get_gump_man();
	return gwin->in_combat() || (uc && uc->get_num_faces_on_screen() > 0) || (gm && gm->gump_mode()) || cheat.in_map_editor();
}

void Smooth_zoom::tick(uint32 now) {
	if (state == State::unknown) {
		init();
	}
	if (state != State::on) {
		return;
	}
	Game_window* gwin = Game_window::get_instance();
	Actor*       av   = gwin->get_main_actor();
	if (!av || !av->get_chunk()) {
		return;
	}
	Image_window* win = gwin->get_win();
	if (!easing() && (win->get_game_width() != set_w || win->get_game_height() != set_h)) {
		// The game area was changed elsewhere (Video options): that is the new normal.
		base_w = set_w = win->get_game_width();
		base_h = set_h = win->get_game_height();
		cur_level = want_level = level_normal;
		cur_factor             = 1.0f;
		win->clear_view_crop();
	}
	if (easing()) {
		step(now);
		return;
	}
	if (now < next_look) {
		return;
	}
	next_look = now + c_look_ms;
	if (held()) {
		return;
	}
	const Tile_coord t     = av->get_tile();
	const int        level = can_zoom() ? Level_at(data, gwin->get_map()->get_num(), t.tx, t.ty) : level_normal;
	if (level != cur_level) {
		start(level, now);
	}
}

void Smooth_zoom::start(int level, uint32 now) {
	Game_window* gwin = Game_window::get_instance();
	want_level        = level;
	from_factor       = cur_factor;
	to_factor         = Level_factor(data, level);
	ease_start        = now;
	ease_ms           = std::max(1, data.ease_ms);
	if (to_factor < from_factor) {
		// Out: the larger area at once, shown cropped to what was on screen, then the crop opens.
		from_tx = gwin->get_scrolltx();
		from_ty = gwin->get_scrollty();
		int w;
		int h;
		Area_at(base_w, base_h, to_factor, w, h);
		set_area(w, h);
		cur_factor = to_factor;
		cur_level  = level;
	}
	step(now);
}

void Smooth_zoom::step(uint32 now) {
	Game_window*  gwin = Game_window::get_instance();
	Image_window* win  = gwin->get_win();
	const float   p    = data.ease_ms <= 0 ? 1.0f : Ease(float(now - ease_start) / float(ease_ms));
	if (p >= 1.0f) {
		finish();
		return;
	}
	const float f = Factor_at(from_factor, to_factor, p);
	// The area drawn now and the factor it was made at.
	const float W  = float(win->get_game_width());
	const float H  = float(win->get_game_height());
	const float fa = cur_factor;
	// The crop's size: what factor f shows of an area made at factor fa.
	const float cw = W * fa / f;
	const float ch = H * fa / f;
	// The smaller view's place and width in the drawn area (the end of a step in, the start of a step out).
	float sx;
	float sy;
	float sw;
	if (to_factor > from_factor) {
		int w;
		int h;
		Area_at(base_w, base_h, to_factor, w, h);
		// Where centring on the Avatar will put that area (Game_window::set_scrolls).
		const Tile_coord t  = gwin->get_main_actor()->get_tile();
		const int        tx = DECR_TILE(t.tx, (w / c_tilesize) / 2);
		const int        ty = DECR_TILE(t.ty, (h / c_tilesize) / 2);
		sx                  = float(Tile_delta(tx, gwin->get_scrolltx()) * c_tilesize);
		sy                  = float(Tile_delta(ty, gwin->get_scrollty()) * c_tilesize);
		sw                  = float(w);
	} else {
		sx = float(Tile_delta(from_tx, gwin->get_scrolltx()) * c_tilesize);
		sy = float(Tile_delta(from_ty, gwin->get_scrollty()) * c_tilesize);
		sw = W * cur_factor / from_factor;
	}
	// Between the whole area (s = 0) and the smaller view (s = 1), by size.
	const float s = sw < W ? std::clamp((W - cw) / (W - sw), 0.0f, 1.0f) : 0.0f;
	float       x = sx * s;
	float       y = sy * s;
	x             = std::clamp(x, 0.0f, std::max(0.0f, W - cw));
	y             = std::clamp(y, 0.0f, std::max(0.0f, H - ch));
	win->set_view_crop(x, y, cw, ch);
	gwin->set_painted();    // Present the new crop this frame.
}

void Smooth_zoom::finish() {
	Game_window*  gwin = Game_window::get_instance();
	Image_window* win  = gwin->get_win();
	ease_ms            = 0;
	win->clear_view_crop();
	if (to_factor > cur_factor) {
		// In: now the smaller area itself.
		int w;
		int h;
		Area_at(base_w, base_h, to_factor, w, h);
		set_area(w, h);
	}
	cur_factor = to_factor;
	cur_level  = want_level;
	gwin->set_painted();
}

void Smooth_zoom::restore_base() {
	Image_window* win = Game_window::get_instance()->get_win();
	win->clear_view_crop();
	ease_ms = 0;
	if (set_w != base_w || set_h != base_h) {
		set_area(base_w, base_h);
	}
	cur_level = want_level = level_normal;
	cur_factor             = 1.0f;
}

void Smooth_zoom::set_area(int w, int h) {
	set_w = w;
	set_h = h;
	Game_window::get_instance()->set_game_area(w, h);
}
