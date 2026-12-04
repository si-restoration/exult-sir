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

#include "Container_list_gump.h"

#include "Container_list_layout.h"
#include "Dynamic_container_gump.h"
#include "Dynamic_list_widget.h"
#include "Dynamic_shape_widget.h"
#include "Gump_button.h"
#include "Gump_manager.h"
#include "Gump_skin.h"
#include "Inv_model.h"
#include "Mui_router.h"
#include "Mui_widgets.h"
#include "Mui_window.h"
#include "actors.h"
#include "cheat.h"
#include "contain.h"
#include "exult_flx.h"
#include "frflags.h"
#include "game.h"
#include "gamewin.h"
#include "ibuf8.h"
#include "items.h"
#include "misc_buttons.h"
#include "objiter.h"
#include "shapeinf.h"

#ifdef __GNUC__
#	pragma GCC diagnostic push
#	pragma GCC diagnostic ignored "-Wold-style-cast"
#	pragma GCC diagnostic ignored "-Wzero-as-null-pointer-constant"
#	if !defined(__llvm__) && !defined(__clang__)
#		pragma GCC diagnostic ignored "-Wuseless-cast"
#	endif
#endif    // __GNUC__
#include <SDL3/SDL_keyboard.h>
#ifdef __GNUC__
#	pragma GCC diagnostic pop
#endif    // __GNUC__

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>

using namespace Container_list_layout;

namespace {
	class Strings : public GumpStrings {
	public:
		static auto Quantity_() {
			return get_text_msg(0x6D0 - msg_file_start);
		}

		static auto Weight_() {
			return get_text_msg(0x6D1 - msg_file_start);
		}

		static auto DoubleClickToUse() {
			return get_text_msg(0x6D4 - msg_file_start);
		}

		static auto DragToTake() {
			return get_text_msg(0x6D5 - msg_file_start);
		}
	};

	// Ink colour of the scroll art, for rules and the divider.
	constexpr unsigned char ink = 0x8C;

	using List_button = CallbackButton<Container_list_gump>;

	// Top-left corner of an exult.flx button placed with its top-left at
	// (tx, ty), as a hotspot position.
	int button_x(int shnum, int tx) {
		const ShapeID      sid(shnum, 0, SF_EXULT_FLX);
		const Shape_frame* frame = sid.get_shape();
		return tx + (frame ? frame->get_xleft() : 0);
	}

	int button_y(int shnum, int ty) {
		const ShapeID      sid(shnum, 0, SF_EXULT_FLX);
		const Shape_frame* frame = sid.get_shape();
		return ty + (frame ? frame->get_yabove() : 0);
	}
}    // namespace

/*
 *  Takes the presses on the nesting tree (the themed view's left column):
 *  Gump::forward_mouse_down() finds it among the elems, and the click is
 *  worked on the next frame, as the party inventory does.
 */
class Container_tree_hit : public Gump_widget {
public:
	explicit Container_tree_hit(Container_list_gump* owner) : Gump_widget(owner, -1, 0, 0), gump(owner) {}

	bool mouse_down(int mx, int my, MouseButton button) override {
		if (button != MouseButton::Left) {
			return false;
		}
		TileRect tree;
		TileRect list;
		TileRect detail;
		int      row_h = 0;
		if (!gump->column_rects(tree, list, detail, row_h)) {
			return false;
		}
		if (!tree.has_point(mx - gump->get_x(), my - gump->get_y())) {
			return false;
		}
		gump->queue_tree_click(mx, my);
		return true;
	}

	bool mouse_up(int mx, int my, MouseButton button) override {
		ignore_unused_variable_warning(mx, my, button);
		return true;
	}

	bool mouse_drag(int mx, int my) override {
		ignore_unused_variable_warning(mx, my);
		return true;
	}

	void paint() override {}

private:
	Container_list_gump* gump;
};

// The background's gumps.vga shape: the layout's, else the game's scroll.
int Container_list_gump::background_shape(const List_layout& L) {
	return L.bg_shape >= 0 ? L.bg_shape : game->get_shape("gumps/scroll");
}

/*
 *  Create the list view for a container.  shnum is the container's own
 *  gump shape.
 */

Container_list_gump::Container_list_gump(Container_game_object* cont, int initx, int inity, int shnum)
		: Gump(cont, initx, inity, shnum), layout(Gump_info::get_list_layout(shnum)),
		  background(background_shape(layout), 0, SF_GUMPS_VGA) {
	if (!can_widen(layout)) {
		layout.extra_w = 0;    // Draw the background as it is.
	}
	check = new Checkmark_button(this, 0, 0);
	add_elem(check);
	set_picture();
	// The base constructor placed the container's own picture (at its
	// saved spot, if any).  Keep it there and hang the background above it.
	x -= pic_x;
	y -= pic_y;
	// The rows and their scroll controls, and the selected item enlarged.
	list = new Dynamic_list_widget(this, layout.list);
	add_elem(list);
	Dynamic_shape_def preview_def;
	preview_def.field_id  = -1;
	preview_def.pos_x     = layout.preview_x;
	preview_def.pos_y     = layout.preview_y;
	preview_def.shape_num = 0;    // Nothing when nothing is selected.
	preview_def.list_id   = layout.list.field_id;
	preview_def.box_w     = layout.preview_w;
	preview_def.box_h     = layout.preview_h;
	preview               = new Dynamic_shape_widget(this, preview_def);
	add_elem(preview);
	if (layout.nav_left_x >= 0 && layout.nav_right_x >= 0 && layout.nav_y >= 0) {
		auto* prev_button = new List_button(
				this, &Container_list_gump::prev_container, EXULT_FLX_SCROLL_LEFT_SHP,
				button_x(EXULT_FLX_SCROLL_LEFT_SHP, layout.nav_left_x), button_y(EXULT_FLX_SCROLL_LEFT_SHP, layout.nav_y),
				SF_EXULT_FLX);
		auto* next_button = new List_button(
				this, &Container_list_gump::next_container, EXULT_FLX_SCROLL_RIGHT_SHP,
				button_x(EXULT_FLX_SCROLL_RIGHT_SHP, layout.nav_right_x), button_y(EXULT_FLX_SCROLL_RIGHT_SHP, layout.nav_y),
				SF_EXULT_FLX);
		add_elem(prev_button);
		add_elem(next_button);
		nav_prev = prev_button;
		nav_next = next_button;
	}
	hit_widget = new Container_tree_hit(this);
	add_elem(hit_widget);
	if (cont) {
		root = cont->weak_from_this();
	}
}

/*
 *  Gump::~Gump saves the position of the container's picture from x, y,
 *  so move x, y back to the picture first.
 */

Container_list_gump::~Container_list_gump() {
	x += pic_x;
	y += pic_y;
}

/*
 *  Lay out the current container's picture: its hotspot, object area
 *  and checkmark, as Container_gump would, shifted to hang off the
 *  background's bottom-left.
 */

void Container_list_gump::set_picture() {
	const int shnum = get_shapenum();
	TileRect  area{};
	int       checkx = 0;
	int       checky = 0;
	Container_gump::get_layout(shnum, area, checkx, checky);
	if (shnum >= 0 && get_shapefile() == SF_GUMPS_VGA) {
		read_gump_info(shnum, area, checkx, checky);
	}
	const Shape_frame* frame = get_shape();
	const int          w     = frame ? frame->get_width() : 0;
	pic_x                    = picture_left(layout, w) + (frame ? frame->get_xleft() : 0);
	pic_y                    = layout.pic_top + (frame ? frame->get_yabove() : 0);
	if (themed && frame) {
		// Themed: the picture (without the strip its checkmark sat on) hangs
		// outside the window, on its left (else its right when there is no
		// room), its middle level with the window's middle (A).
		const Gump_skin_band band = picture_band();
		pic_body_l                = band.top >= 0 ? band.keep_l : 0;
		pic_body_r                = band.top >= 0 ? band.keep_r : w;
		window_size(win_w, win_h);
		constexpr int gap        = 2;    // Game pixels between the picture and the window.
		Image_window* iwin       = gwin->get_win();
		const int     left_edge  = iwin->get_start_x();
		const int     right_edge = left_edge + iwin->get_full_width();
		const int     bw         = pic_body_r - pic_body_l;
		const bool    left_fits  = x - gap - bw >= left_edge;
		const bool    right_fits = x + win_w + gap + bw <= right_edge;
		pic_left                 = left_fits || !right_fits;
		pic_x                    = (pic_left ? -gap - pic_body_r : win_w + gap - pic_body_l) + frame->get_xleft();
		pic_y                    = (win_h - frame->get_height()) / 2 + frame->get_yabove();
	}
	check_dx = checkx;
	check_dy = checky;
	area.shift(pic_x, pic_y);
	object_area = area;
	check->set_pos(pic_x + checkx, pic_y + checky);
}

/*
 *  The themed window's size in game pixels: the main window size of the UI
 *  Standard (the Quest Journal's, scaled to the display), rounded up to whole
 *  game pixels, and of the same parity as the picture's height so that the
 *  picture's middle and the window's middle fall on the same pixel.
 */

void Container_list_gump::window_size(int& gw, int& gh) const {
	Image_window* iwin = gwin->get_win();
	const float   f    = std::max(0.2f, iwin->get_ui_scale_factor(Image_window::UiLayerGumps));
	const float   s    = Mui_theme::ui_scale(iwin->get_display_width(), iwin->get_display_height(), Mui::menu_scale());
	int           w    = 0;
	int           h    = 0;
	Mui_window::main_size(iwin->get_display_width(), iwin->get_display_height(), s, w, h);
	// Where the picture and the window cannot both fit the display, the window shrinks
	// (the same aspect ratio) to leave the picture its room, down to a little over half.
	{
		const int   margin = std::max(1, static_cast<int>(std::lround(Mui_window::margin_ref * s)));
		const float pic_w  = float(std::max(0, pic_body_r - pic_body_l) + 2) * f;
		const float avail  = float(iwin->get_display_width() - 2 * margin) - pic_w;
		const float k      = std::clamp(avail / float(std::max(1, w)), 0.55f, 1.0f);
		w                  = std::max(1, static_cast<int>(std::lround(float(w) * k)));
		h                  = std::max(1, static_cast<int>(std::lround(float(h) * k)));
	}
	gw                       = std::max(1, static_cast<int>(std::ceil(float(w) / f)));
	gh                       = std::max(1, static_cast<int>(std::ceil(float(h) / f)));
	const Shape_frame* frame = get_shape();
	if (frame && ((gh - frame->get_height()) & 1)) {
		gh++;
	}
}

// The picture without its strip, screen pixels (themed).
TileRect Container_list_gump::picture_body_rect() const {
	const Shape_frame* frame = get_shape();
	if (!frame) {
		return TileRect(0, 0, 0, 0);
	}
	return TileRect(
			x + pic_x - frame->get_xleft() + pic_body_l, y + pic_y - frame->get_yabove(), pic_body_r - pic_body_l,
			frame->get_height());
}

// Is a screen point on the picture's art?
bool Container_list_gump::on_picture(int sx, int sy) const {
	const Shape_frame* frame = get_shape();
	return frame && frame->has_point(sx - x - pic_x, sy - y - pic_y);
}

/*
 *  The layout needs the background frame it was made for (one frame of
 *  its size, hotspot at its top-left).  A mod that replaces the art
 *  without a layout to match gets the picture view, as does a gump
 *  whose layout is off.
 */

bool Container_list_gump::is_available(int shnum) {
	const List_layout L = Gump_info::get_list_layout(shnum);
	if (L.off) {
		return false;
	}
	const int bg = background_shape(L);
	if (bg < 0) {
		return false;
	}
	const ShapeID      sid(bg, 0, SF_GUMPS_VGA);
	const Shape_frame* frame = sid.get_shape();
	return frame && frame->get_width() == L.bg_width && frame->get_height() == L.bg_height && frame->get_xleft() == 0
		   && frame->get_yabove() == 0;
}

Gump* Container_list_gump::clone(Container_game_object* cont, int initx, int inity) {
	return new Container_list_gump(cont, initx, inity, get_shapenum());
}

/*
 *  Screen area: the widened background and the container's picture.
 */

TileRect Container_list_gump::get_rect() const {
	if (themed && win_w > 0) {
		// The window and the picture beside it (without its strip).
		return TileRect(x, y, win_w, win_h).add(picture_body_rect());
	}
	TileRect           rect(x, y, total_w(layout), layout.bg_height);
	const Shape_frame* frame = get_shape();
	if (frame) {
		rect = rect.add(
				TileRect(x + pic_x - frame->get_xleft(), y + pic_y - frame->get_yabove(), frame->get_width(), frame->get_height()));
	}
	return rect;
}

bool Container_list_gump::has_point(int sx, int sy) const {
	if (themed && win_w > 0) {
		if (TileRect(x, y, win_w, win_h).has_point(sx, sy) || (picture_body_rect().has_point(sx, sy) && on_picture(sx, sy))) {
			return true;
		}
		for (const auto* w : elems) {
			if (w && w->on_widget(sx, sy)) {
				return true;
			}
		}
		return false;
	}
	const int lx = sx - x;
	const int ly = sy - y;
	if (close_rect.w > 0 && close_rect.has_point(sx, sy)) {
		return true;    // The themed X can sit in the title bar above the art or on its transparent margin.
	}
	if (lx >= 0 && lx < total_w(layout) && ly >= 0 && ly < layout.bg_height) {
		const Shape_frame* frame = background.get_shape();
		if (frame && frame->has_point(source_column(layout, lx), ly)) {
			return true;
		}
	}
	if (on_picture(sx, sy)) {
		return true;
	}
	for (const auto* w : elems) {
		if (w && w->on_widget(sx, sy)) {
			return true;
		}
	}
	return false;
}

/*
 *  The gump and the picture's objects (which may stick out of it).
 */

TileRect Container_list_gump::get_dirty() {
	TileRect rect = get_rect();
	if (!container) {
		return rect;
	}
	Object_iterator next(container->get_objects());
	Game_object*    obj;
	while ((obj = next.get_next()) != nullptr) {
		const TileRect orect = Gump::get_shape_rect(obj);
		if (orect.w > 0 && orect.h > 0) {
			rect = rect.add(orect);
		}
	}
	return rect;
}

/*
 *  Where an object is drawn: in the picture if it was found there, or
 *  if its row is scrolled out of view; else centred in its row's icon
 *  cell.
 */

void Container_list_gump::get_shape_location(const Game_object* obj, int& ox, int& oy) const {
	if (obj != picture_hit && obj->get_shape()) {
		list->sync_rows();
		if (list->row_location(obj, ox, oy)) {
			return;
		}
	}
	Gump::get_shape_location(obj, ox, oy);
}

TileRect Container_list_gump::get_shape_rect(const Game_object* obj) const {
	const Shape_frame* frame = obj->get_shape();
	if (!frame) {
		return TileRect(0, 0, 0, 0);
	}
	int ox;
	int oy;
	get_shape_location(obj, ox, oy);
	return TileRect(ox - frame->get_xleft(), oy - frame->get_yabove(), frame->get_width(), frame->get_height());
}

/*
 *  In the list, the whole row is the hit target.  In the picture, the
 *  top-most object under the point, as in the picture view.
 */

Game_object* Container_list_gump::find_object(int mx, int my) {
	picture_hit      = nullptr;
	Game_object* row = list->object_at(mx, my);
	if (row) {
		return row;
	}
	if (!container) {
		return nullptr;
	}
	Game_object*    found = nullptr;
	Object_iterator next(container->get_objects());
	Game_object*    obj;
	while ((obj = next.get_next()) != nullptr) {
		const Shape_frame* frame = obj->get_shape();
		if (!frame || !Gump::get_shape_rect(obj).has_point(mx, my)) {
			continue;
		}
		int ox;
		int oy;
		Gump::get_shape_location(obj, ox, oy);
		if (frame->has_point(mx - ox, my - oy)) {
			found = obj;    // Keep the last: it's painted on top.
		}
	}
	picture_hit = found;
	return found;
}

void Container_list_gump::object_pressed(Game_object* obj) {
	list->select_object(obj, true);
}

/*
 *  Add an object.  A drop on a row or on an object in the picture goes
 *  to that object, as in the picture view (into a bag, or onto a
 *  matching stack).  A drop elsewhere on the picture stays where it was
 *  dropped.  Anything else goes into the container with tx/ty unset, so
 *  the picture places it.  If mx, my, sx, sy are all -2, tx/ty are
 *  already correct.
 *
 *  Output: false if cannot add it.
 */

bool Container_list_gump::add(Game_object* obj, int mx, int my, int sx, int sy, bool dont_check, bool combine) {
	ignore_unused_variable_warning(combine);
	if (!container || (!cheat.in_hack_mover() && !dont_check && !container->has_room(obj))) {
		return false;    // Full.
	}
	Game_object* onobj = find_object(mx, my);
	if (onobj && onobj != obj && onobj->drop(obj)) {
		list->select_object(onobj, true);
		return true;
	}
	if (!container->add(obj, dont_check)) {    // DON'T combine here.
		return false;
	}
	const bool keep_pos = mx == -2 && my == -2 && sx == -2 && sy == -2;
	if (!keep_pos) {
		if (sx != -1 && sy != -1 && on_picture(mx, my)) {
			place_object(obj, sx, sy);
		} else {
			obj->set_shape_pos(255, 255);
		}
	}
	list->select_object(obj, true);
	return true;
}

/*
 *  Remove an object.  If it was selected, the row that takes its place
 *  (or the new last row) is selected.
 */

void Container_list_gump::remove(Game_object* obj) {
	if (obj == picture_hit) {
		picture_hit = nullptr;
	}
	list->object_removed(obj);
	Gump::remove(obj);
}

/*
 *  Paint the background, the list and the selected item.
 */

void Container_list_gump::paint() {
	if (skin_pass) {
		paint_art();
		return;
	}
	if (close_rect.w > 0 || themed) {
		// No longer themed: the checkmark and the picture go back to their places.
		close_rect = TileRect(0, 0, 0, 0);
		themed     = false;
		last_frame.reset();
		list->set_show_count(true);
		list->set_hide_hidden(false);
		list->set_geometry(layout.list.pos_x, layout.list.pos_y, layout.list.width, layout.list.rows, layout.list.row_height);
		preview->set_box(layout.preview_x, layout.preview_y, layout.preview_w, layout.preview_h);
		set_picture();
	}
	paint_background();
	// The container's picture, over the bottom roller's left end.
	if (get_shape()) {
		paint_shape(x + pic_x, y + pic_y);
	}
	gwin->set_painted();

	list->sync_rows();
	paint_title();
	paint_panel();
	// The rows and scroll controls, the preview and the arrows.
	paint_elems();
	// The picture's objects, placed and drawn as in the picture view.
	paint_objects();

	// Outline selections in this gump, in the list and in the picture.
	const Game_object_shared_vector& sel_objs = cheat.get_selected();
	for (const auto& it : sel_objs) {
		Game_object* obj = it.get();
		if (container != obj->get_owner()) {
			continue;
		}
		int ox;
		int oy;
		if (list->row_location(obj, ox, oy)) {
			obj->ShapeID::paint_outline(ox, oy, HIT_PIXEL);
		}
		Gump::get_shape_location(obj, ox, oy);
		obj->ShapeID::paint_outline(ox, oy, HIT_PIXEL);
	}
}

/*
 *  Run the widgets each frame: the list's callbacks and the scroll
 *  arrows' auto-repeat.  Called from Gump_manager::update_gumps().
 */

void Container_list_gump::update_gump() {
	const unsigned changes = gumpman->get_chain_changes();
	// Clicks on the tree (worked here, not in the press), then the node chosen.
	if (!tree_clicks.empty()) {
		const auto clicks = std::move(tree_clicks);
		tree_clicks.clear();
		for (const auto& [mx, my] : clicks) {
			if (tree && skin) {
				const TileRect r = skin->to_skin(TileRect(mx, my, 1, 1));
				tree_focus       = true;
				tree->on_mouse_down(r.x, r.y, 1);
				tree->on_mouse_up(r.x, r.y, 1, true);
				tree_state = tree->state.serialise();
				gwin->set_all_dirty();
			}
		}
	}
	if (!pending_node.empty()) {
		const std::string id = std::move(pending_node);
		pending_node.clear();
		for (const auto& [nid, weak] : tree_conts) {
			const auto shared = weak.lock();
			if (nid == id && shared && shared->as_container() && shared->as_container() != container) {
				show_container(shared->as_container());
				break;
			}
		}
	}
	for (auto* w : elems) {
		if (w && w->run()) {
			gwin->set_all_dirty();
			// Usecode run by the widget may have closed this gump (or
			// opened another): touch nothing more of `this`.
			if (gumpman->get_chain_changes() != changes) {
				return;
			}
		}
	}
}

/*
 *  Paint the background in three slices: its left part, the plain strip
 *  repeated, and its right part shifted right.
 */

void Container_list_gump::paint_background() {
	Image_buffer8*  ib   = gwin->get_win()->get_ib8();
	auto            save = ib->SaveClip();
	const TileRect& clip = save.Rect();

	auto draw = [&](int dest_x, int w, int shift) {
		const TileRect r = TileRect(x + dest_x, y, w, layout.bg_height).intersect(clip);
		if (r.w > 0 && r.h > 0) {
			ib->set_clip(r.x, r.y, r.w, r.h);
			background.paint_shape(x + shift, y);
		}
	};
	if (layout.extra_w <= 0) {
		draw(0, layout.bg_width, 0);
		return;
	}
	const int strip_x0 = layout.strip_x0;
	const int strip_x1 = layout.strip_x1;
	const int extra_w  = layout.extra_w;
	draw(0, strip_x1, 0);
	const int strip_w = strip_x1 - strip_x0;
	for (int d = strip_x1; d < strip_x1 + extra_w; d += strip_w) {
		draw(d, std::min(strip_w, strip_x1 + extra_w - d), d - strip_x0);
	}
	draw(strip_x1 + extra_w, layout.bg_width - strip_x1, extra_w);
}

/*
 *  The container's name over the list, with a rule under it, and the
 *  dotted divider between the columns.
 */

void Container_list_gump::paint_title() {
	Image_buffer8* ib   = gwin->get_win()->get_ib8();
	const int      tx   = x + layout.title_x;
	const int      ty   = y + layout.title_y;
	const int      tw   = layout.title_w;
	const int      font = layout.title_font;

	// Centred between the arrows.
	const std::string title = Dynamic_list_widget::fit_text(
			font, container ? Dynamic_list_widget::display_name(container) : std::string(), tw - 28);
	sman->paint_text(font, title.c_str(), tx + (tw - sman->get_text_width(font, title.c_str())) / 2, ty - 2);
	if (tw > 8) {
		ib->fill_hline8(ink, tw - 8, tx + 4, ty + 8);
	}

	// A faint dotted divider between the two columns.
	for (int dy = layout.divider_y0; dy < layout.divider_y1; dy++) {
		if (dy % 3) {
			ib->put_pixel8(ink, x + layout.divider_x, y + dy);
		}
	}
}

/*
 *  Right column: the selected item's name and details.  The bound shape
 *  widget paints it enlarged.
 */

void Container_list_gump::paint_panel() {
	Game_object* obj = list->get_object(0);
	if (!obj) {
		return;    // Empty container: plain parchment.
	}
	Image_buffer8* ib    = gwin->get_win()->get_ib8();
	const int      px    = x + layout.panel_x;
	const int      ty    = y + layout.panel_y;
	const int      pw    = layout.panel_w;
	const int      font  = layout.panel_font;
	const int      small = layout.panel_small_font;

	const std::string name = Dynamic_list_widget::fit_text(font, Dynamic_list_widget::display_name(obj), pw - 2);
	sman->paint_text(font, name.c_str(), px + (pw - sman->get_text_width(font, name.c_str())) / 2, ty - 2);
	if (pw > 16) {
		ib->fill_hline8(ink, pw - 16, px + 8, ty + 8);
	}

	char      quantity[48];
	char      weight[48];
	const int wt = obj->get_weight();    // In tenths of a stone.
	snprintf(quantity, sizeof(quantity), "%s %d", Strings::Quantity_(), obj->get_quantity());
	snprintf(weight, sizeof(weight), "%s %d.%d", Strings::Weight_(), wt / 10, wt % 10);
	const char* lines[] = {quantity, weight, "", Strings::DoubleClickToUse(), Strings::DragToTake()};
	int         ly      = ty + 66;
	for (const char* line : lines) {
		if (*line) {
			const std::string s = Dynamic_list_widget::fit_text(small, line, pw);
			sman->paint_text(small, s.c_str(), px + (pw - sman->get_text_width(small, s.c_str())) / 2, ly);
		}
		ly += 8;
	}
}

/*
 *  The list view is themed unless the shown container's gump shape opts
 *  out (gump_theme mode 0).
 */

bool Container_list_gump::themable() const {
	return Gump_theme::wants(Gump_info::get_gump_info(get_shapenum()), true);
}

/*
 *  Themed paint (see Gump_skin.h).  The art pass paints the container's
 *  picture with its tick and objects, the enlarged item, the rows' icons
 *  and the selection outlines; the skin gets everything else.
 */

void Container_list_gump::paint_art() {
	if (get_shape()) {
		paint_shape(x + pic_x, y + pic_y);
		// The strip the checkmark sat on goes: the X is in the title bar.
		const Shape_frame* f = get_shape();
		int                tdx;
		int                tdy;
		Gump_skin::tick_centre(tdx, tdy);
		Gump_skin::erase_band(
				gwin->get_win()->get_ib8(), *this, x + pic_x, y + pic_y, check_dx + f->get_xleft() + tdx,
				check_dy + f->get_yabove() + tdy);
	}
	gwin->set_painted();
	list->sync_rows();
	for (auto* elem : elems) {
		if (auto* preview = dynamic_cast<Dynamic_shape_widget*>(elem)) {
			preview->paint();
		}
	}
	list->paint_art();
	paint_objects();

	const Game_object_shared_vector& sel_objs = cheat.get_selected();
	for (const auto& it : sel_objs) {
		Game_object* obj = it.get();
		if (container != obj->get_owner()) {
			continue;
		}
		int ox;
		int oy;
		if (list->row_location(obj, ox, oy)) {
			obj->ShapeID::paint_outline(ox, oy, HIT_PIXEL);
		}
		Gump::get_shape_location(obj, ox, oy);
		obj->ShapeID::paint_outline(ox, oy, HIT_PIXEL);
	}
}

namespace {
	// A rule along a game-pixel row from x0, w wide, as thin as the
	// panel's gold rule.
	void skin_rule(Gump_skin& skin, int x0, int w, int gy, Mui_colour c) {
		Mui_painter& p     = skin.painter();
		TileRect     r     = skin.to_skin(TileRect(x0, gy, w, 1));
		const int    thick = std::min(std::max(1, r.h), std::max(1, p.px(1.5f)));
		r.y += (r.h - thick) / 2;
		r.h = thick;
		p.fill_rect(r, skin.theme().colour(c));
	}
}    // namespace

/*
 *  The themed view is a main window of the UI Standard: the standard
 *  title bar, then the nesting tree, the list and the selected item's
 *  details in the columns of the column rule (Mui_window::columns), the
 *  rows as high as a control. Everything is laid out in display pixels from
 *  the theme, then mapped to the game pixels the list, the preview and the
 *  picture's objects live in. The container's picture hangs outside the
 *  window, on its left (A).
 */

void Container_list_gump::paint_skin(Gump_skin& skin) {
	if (!themed) {
		themed = true;
		gwin->set_all_dirty();
	}
	// Place the picture and keep the whole on screen (R11); the side the
	// picture is on depends on where the window is.
	for (int pass = 0; pass < 2; pass++) {
		const int ow = win_w;
		const int oh = win_h;
		const int ox = pic_x;
		const int oy = pic_y;
		set_picture();
		if (ow != win_w || oh != win_h || ox != pic_x || oy != pic_y) {
			gwin->set_all_dirty();
		}
		if (!isOffscreen(true)) {
			break;
		}
		set_pos();
		gwin->set_all_dirty();
	}
	const Mui_theme&      th   = skin.theme();
	Image_window*         iwin = gwin->get_win();
	const float           s    = Mui_theme::ui_scale(iwin->get_display_width(), iwin->get_display_height(), Mui::menu_scale());
	const TileRect        panel(x, y, win_w, win_h);
	const Mui_frame_rects fr = Mui_window::frame_layout(th, s, skin.to_skin(panel), 0);
	const TileRect        none(0, 0, 0, 0);
	if (!skin.base_valid(panel, none, none)) {
		Mui_painter bp(skin.base_buffer(), th, s);
		const int   top = fr.title.y + fr.title.h;
		Mui_window::paint_chrome(
				bp, fr,
				TileRect(fr.inner.x + fr.pad, top + fr.pad, fr.inner.w - 2 * fr.pad, fr.inner.y + fr.inner.h - top - 2 * fr.pad));
		skin.store_base();
	}
	last_frame      = std::make_unique<Mui_frame_rects>(fr);
	skin.role_fonts = true;    // One font scale in the window (R4).
	Mui_painter p(skin.painter().get_buf(), th, s);
	auto        px = [s](float ref) {
        return ref <= 0 ? 0 : std::max(1, static_cast<int>(std::lround(ref * s)));
	};
	skin_k = std::max(1, skin.to_skin(TileRect(0, 0, 1, 1)).w);
	// The title bar: the container's name and the one X (the checkmark's button moves under it).
	Mui_window::paint_title_text(p, fr, title_text(), Mui_font_role::title);
	{
		close_rect         = skin.to_game(fr.close);
		const TileRect cur = check->get_rect();
		const int      dx  = close_rect.x + (close_rect.w - cur.w) / 2 - cur.x;
		const int      dy  = close_rect.y + (close_rect.h - cur.h) / 2 - cur.y;
		if (dx || dy) {
			check->set_pos(check->get_x() + dx, check->get_y() + dy);
		}
		Mui_button close_x("mui.close", "", Mui_button::Style::flat);
		close_x.has_icon         = true;
		close_x.icon             = Mui_icon::close;
		close_x.surface_override = th.bevelled() ? th.colour(Mui_colour::frame) : th.colour(Mui_colour::window);
		close_x.flat_ink         = th.bevelled() ? Mui_colour::title_text : Mui_colour::text;
		close_x.rect             = fr.close;
		close_x.paint(p);
	}

	// The body, inset as the other windows' (their box pads by 4), and its columns.
	const int      top = fr.title.y + fr.title.h;
	const TileRect page(fr.inner.x + fr.pad, top + fr.pad, fr.inner.w - 2 * fr.pad, fr.inner.y + fr.inner.h - top - 2 * fr.pad);
	const TileRect body(page.x + px(4), page.y + px(4), page.w - 2 * px(4), page.h - 2 * px(4));
	int            tree_w = 0;
	int            list_w = 0;
	int            det_w  = 0;
	Mui_window::columns(body.w, fr.pad, true, true, tree_w, list_w, det_w);
	const TileRect tree_r(body.x, body.y, tree_w, body.h);
	const TileRect list_r(tree_r.x + tree_w + fr.pad, body.y, list_w, body.h);
	const TileRect det_r(list_r.x + list_w + fr.pad, body.y, det_w, body.h);
	const int      row_px = px(th.metrics.control_h);
	{
		const TileRect gt         = skin.to_game(tree_r);
		const TileRect gl         = skin.to_game(list_r);
		const TileRect gd         = skin.to_game(det_r);
		const int      rh         = std::max(1, static_cast<int>(std::lround(float(row_px) / float(skin_k))));
		constexpr int  controls_w = 15;    // The scroll controls right of the rows.
		const int      rows       = std::max(1, gl.h / rh);
		list->set_show_count(false);
		list->set_hide_hidden(true);
		list->set_geometry(gl.x - x, gl.y - y, std::max(8, gl.w - controls_w), rows, rh);
		col_tree   = TileRect(gt.x - x, gt.y - y, gt.w, gt.h);
		col_list   = TileRect(gl.x - x, gl.y - y, gl.w, gl.h);
		col_detail = TileRect(gd.x - x, gd.y - y, gd.w, gd.h);
		col_row_h  = rh;
	}
	// The rules between the columns.
	const uint8 c_line  = th.colour(Mui_colour::frame_dark);
	const uint8 c_panel = th.colour(Mui_colour::panel);
	p.vline(tree_r.x + tree_r.w + fr.pad / 2, body.y, body.h, c_line);
	p.vline(list_r.x + list_r.w + fr.pad / 2, body.y, body.h, c_line);

	// The nesting tree.
	sync_tree();
	if (tree) {
		int tw  = 0;
		int tht = 0;
		tree->measure(p, tree_r.w, tw, tht);
		tree_scroll            = std::clamp(tree_scroll, 0, std::max(0, tht - tree_r.h));
		tree->rect             = TileRect(tree_r.x, tree_r.y - tree_scroll, tree_r.w, tht);
		tree->surface_override = c_panel;
		p.push_clip(tree_r);
		tree->paint(p);
		p.pop_clip();
		if (tree_focus) {
			p.frame_rect(tree_r, std::max(1, p.px(1.5f)), th.colour(Mui_colour::accent));
		}
	}

	// The selected item: its name, the item enlarged in its box, and its details.
	Game_object*   obj = list->get_object(0);
	const TileRect gd(x + col_detail.x, y + col_detail.y, col_detail.w, col_detail.h);
	const int      small_h
			= std::max(8, static_cast<int>(std::lround(float(p.line_height(Mui_font_role::small)) * 1.35f / float(skin_k))));
	const int head_h
			= std::max(10, static_cast<int>(std::lround(float(p.line_height(Mui_font_role::heading)) * 1.2f / float(skin_k))));
	const int lines_h = 5 * small_h;
	const int box_h   = std::max(8, std::min(gd.w, gd.h - head_h - lines_h - 6));
	preview->set_box(gd.x - x, gd.y + head_h + 3 - y, gd.w, box_h);
	if (obj) {
		const TileRect name_r(gd.x, gd.y, gd.w, head_h);
		skin.text(
				Dynamic_list_widget::display_name(obj), gd.x + gd.w / 2, gd.y, 2, 0, layout.panel_font, Mui_colour::text,
				Mui_colour::panel, &name_r);
		if (gd.w > 16) {
			skin_rule(skin, gd.x + 4, gd.w - 8, gd.y + head_h, Mui_colour::accent);
		}
		char      quantity[48];
		char      weight[48];
		const int wt = obj->get_weight();    // In tenths of a stone.
		snprintf(quantity, sizeof(quantity), "%s %d", Strings::Quantity_(), obj->get_quantity());
		snprintf(weight, sizeof(weight), "%s %d.%d", Strings::Weight_(), wt / 10, wt % 10);
		const char* lines[] = {quantity, weight, "", Strings::DoubleClickToUse(), Strings::DragToTake()};
		int         ly      = gd.y + head_h + 3 + box_h + 3;
		for (const char* line : lines) {
			if (*line) {
				const TileRect line_r(gd.x, ly, gd.w, small_h);
				skin.text(
						line, gd.x + gd.w / 2, ly, 2, 0, layout.panel_small_font, Mui_font_role::small, Mui_colour::text,
						Mui_colour::panel, &line_r);
			}
			ly += small_h;
		}
	}

	// The rows and their scroll controls.
	list->paint_skin(skin);
}

Gump_skin_band Container_list_gump::picture_band() const {
	const Shape_frame* f = get_shape();
	if (!f) {
		return {};
	}
	int tdx;
	int tdy;
	Gump_skin::tick_centre(tdx, tdy);
	const Gump_skin::Art_band b = Gump_skin::find_band(*this, check_dx + f->get_xleft() + tdx, check_dy + f->get_yabove() + tdy);
	return {b.top, b.bottom, b.keep_l, b.keep_r};
}

bool Container_list_gump::frame_metrics(Mui_frame_rects& out) const {
	if (!themed || !last_frame) {
		return false;
	}
	out = *last_frame;
	return true;
}

std::string Container_list_gump::title_text() const {
	if (!container) {
		return std::string();
	}
	std::string  name = Dynamic_list_widget::display_name(container);
	Game_object* up   = container->get_owner();
	while (up && !up->as_actor()) {
		up = up->get_owner();
	}
	Actor* who = up ? up->as_actor() : nullptr;
	if (who && (who == gwin->get_main_actor() || who->get_flag(Obj_flags::in_party))) {
		std::string n = who->get_npc_name();
		name          = (n.empty() ? who->get_name() : n) + ": " + name;
	}
	return name;
}

bool Container_list_gump::picture_centres(int& picture_cx, int& window_cx) const {
	const Shape_frame* frame = get_shape();
	if (!themed || !last_frame || !skin || !frame) {
		return false;
	}
	const Gump_skin_band band   = picture_band();
	const int            body_l = band.top >= 0 ? band.keep_l : 0;
	const int            body_r = band.top >= 0 ? band.keep_r : frame->get_width();
	const int            left   = x + pic_x - frame->get_xleft();
	const TileRect       body   = skin->to_skin(TileRect(left + body_l, y + pic_y, body_r - body_l, 1));
	picture_cx                  = body.x + body.w / 2;
	window_cx                   = last_frame->frame.x + last_frame->frame.w / 2;
	return true;
}

bool Container_list_gump::close_centre(int& gx, int& gy) const {
	if (!themed || close_rect.w <= 0) {
		return false;
	}
	gx = close_rect.x + close_rect.w / 2;
	gy = close_rect.y + close_rect.h / 2;
	return true;
}

Gump_button* Container_list_gump::on_button(int mx, int my) {
	if (close_rect.w > 0 && close_rect.has_point(mx, my)) {
		return check;
	}
	Gump_button* found = Gump::on_button(mx, my);
	// The themed view has the tree instead of the arrows that stepped through the containers.
	if (themed && found && (found == nav_prev || found == nav_next)) {
		return nullptr;
	}
	return found;
}

Gump_widget* Container_list_gump::forward_mouse_down(int mx, int my, MouseButton button) {
	Gump_widget* w = Gump::forward_mouse_down(mx, my, button);
	if (w != hit_widget) {
		tree_focus = false;    // A press elsewhere takes the keys back to the list.
	}
	return w;
}

/*
 *  Keys in the themed view: Tab moves the keyboard between the tree and the
 *  list; with the tree focused the arrows, Home, End, + and - work it.
 */

bool Container_list_gump::key_down(SDL_Keycode chr, SDL_Keycode unicode) {
	if (themed && tree) {
		if (chr == SDLK_TAB) {
			tree_focus = !tree_focus;
			gwin->set_all_dirty();
			return true;
		}
		if (tree_focus) {
			switch (chr) {
			case SDLK_UP:
			case SDLK_DOWN:
			case SDLK_LEFT:
			case SDLK_RIGHT:
			case SDLK_HOME:
			case SDLK_END:
			case SDLK_PLUS:
			case SDLK_MINUS:
			case SDLK_KP_PLUS:
			case SDLK_KP_MINUS:
			case SDLK_RETURN:
			case SDLK_KP_ENTER:
				tree->on_key(chr, 0);
				tree_state = tree->state.serialise();
				gwin->set_all_dirty();
				return true;
			default:
				break;
			}
		}
	}
	return Gump::key_down(chr, unicode);
}

void Container_list_gump::queue_tree_click(int mx, int my) {
	tree_clicks.emplace_back(mx, my);
}

bool Container_list_gump::column_rects(TileRect& tree_r, TileRect& list_r, TileRect& detail_r, int& row_h) const {
	if (!themed || col_tree.w <= 0) {
		return false;
	}
	tree_r   = col_tree;
	list_r   = col_list;
	detail_r = col_detail;
	row_h    = col_row_h;
	return true;
}

/*
 *  The tree: the gump's own container and the containers inside it, one
 *  node each, rebuilt when what they hold changes. The open nodes are kept
 *  across rebuilds; the node of the shown container is selected, and its
 *  parents opened when it changes.
 */

void Container_list_gump::tree_node_fill(Container_game_object* cont, Mui_tree_node& node, std::string& sig, int depth) {
	char id[40];
	snprintf(id, sizeof(id), "c%llx", static_cast<unsigned long long>(reinterpret_cast<std::uintptr_t>(cont)));
	node.id    = id;
	node.label = Dynamic_list_widget::display_name(cont);
	int items  = 0;
	{
		Object_iterator next(cont->get_objects());
		Game_object*    obj;
		while ((obj = next.get_next()) != nullptr) {
			items += obj->get_shape() && !Inv_model::is_hidden(obj) ? 1 : 0;
		}
	}
	node.count = items;
	sig += std::string(id) + ":" + std::to_string(depth) + ":" + node.label + ":" + std::to_string(items) + ";";
	tree_conts.emplace_back(node.id, cont->weak_from_this());
	Object_iterator next(cont->get_objects());
	Game_object*    obj;
	while ((obj = next.get_next()) != nullptr) {
		if (can_step_into(obj)) {
			Mui_tree_node child;
			tree_node_fill(obj->as_container(), child, sig, depth + 1);
			node.children.push_back(std::move(child));
		}
	}
}

void Container_list_gump::sync_tree() {
	const auto             locked = root.lock();
	Container_game_object* top    = locked ? locked->as_container() : container;
	if (!top) {
		tree.reset();
		return;
	}
	Mui_tree_node rootnode;
	std::string   sig;
	tree_conts.clear();
	tree_node_fill(top, rootnode, sig, 0);
	if (!tree || sig != tree_sig) {
		if (tree) {
			tree_state = tree->state.serialise();
		}
		tree_sig = sig;
		std::vector<Mui_tree_node> nodes;
		nodes.push_back(std::move(rootnode));
		const std::string root_id = nodes.front().id;
		tree                      = std::make_unique<Mui_tree>("cont.tree", std::move(nodes), [this](const std::string& id) {
            pending_node = id;
        });
		if (!tree_seen) {
			tree_seen = true;
			tree->expand_all_under(root_id);    // Every bag shows at first.
		} else {
			tree->state.parse(tree_state);
		}
		tree->on_toggle = [this] {
			tree_state = tree->state.serialise();
		};
		tree_state = tree->state.serialise();
		tree_shown.clear();
	}
	const std::string shown = tree_node_of(container);
	if (!shown.empty()) {
		if (shown != tree_shown) {
			tree->reveal(shown);    // Its parents open once, when it changes.
			tree_shown = shown;
		}
		tree->state.set_selected(shown);
	} else if (pending_node.empty()) {
		pending_node = tree->get_nodes().front().id;    // The shown one is gone: back to the gump's own.
	}
}

std::string Container_list_gump::tree_node_of(const Game_object* cont) const {
	for (const auto& [id, weak] : tree_conts) {
		const auto shared = weak.lock();
		if (shared && shared.get() == cont) {
			return id;
		}
	}
	return std::string();
}

int Container_list_gump::tree_node_count() const {
	return static_cast<int>(tree_conts.size());
}

bool Container_list_gump::tree_is_open(const std::string& id) const {
	return tree && tree->is_open(id);
}

std::string Container_list_gump::tree_selected() const {
	return tree ? tree->state.get_selected() : std::string();
}

void Container_list_gump::tree_select(const std::string& id) {
	pending_node = id;
	if (tree && tree->has_node(id)) {
		tree->reveal(id);
		tree_state = tree->state.serialise();
	}
}

bool Container_list_gump::tree_centre(const std::string& id, bool box, int& gx, int& gy) const {
	TileRect r;
	if (!themed || !tree || !skin || !tree->has_node(id)) {
		return false;
	}
	if (!tree->find_part(tree->id + "." + id + (box ? ".box" : ""), r)) {
		return false;
	}
	const TileRect g = skin->to_game(r);
	gx               = g.x + g.w / 2;
	gy               = g.y + g.h / 2;
	const TileRect area(x + col_tree.x, y + col_tree.y, col_tree.w, col_tree.h);
	return area.has_point(gx, gy);    // Not scrolled out of the column.
}

int Container_list_gump::strip_leftover(int gump_shape, bool& has_strip) {
	const ShapeID      pic(gump_shape, 0, SF_GUMPS_VGA);
	const Shape_frame* frame = pic.get_shape();
	if (!frame) {
		return -1;
	}
	TileRect area{};
	int      cx = 0;
	int      cy = 0;
	Container_gump::get_layout(gump_shape, area, cx, cy);
	read_gump_info(gump_shape, area, cx, cy);
	int tdx;
	int tdy;
	Gump_skin::tick_centre(tdx, tdy);
	const Gump_skin::Art_band band = Gump_skin::find_band(pic, cx + frame->get_xleft() + tdx, cy + frame->get_yabove() + tdy);
	has_strip                      = band.top >= 0;
	return band.leftover;
}

bool Container_list_gump::proportions_ok(std::string& why) const {
	if (!themed || col_tree.w <= 0 || !skin) {
		why = "not themed";
		return false;
	}
	const int   body_w = col_tree.w + col_list.w + col_detail.w;    // Less two gaps.
	const int   tol    = 2;                                         // Game pixels of rounding.
	std::string out;
	// The tree takes tree_pct of the body, the list list_pct of what is left.
	const int gap_g = std::max(0, col_list.x - (col_tree.x + col_tree.w));
	const int total = body_w + 2 * gap_g;
	if (std::abs(col_tree.w * 100 - total * Mui_window::tree_pct) > tol * 100) {
		out += " tree " + std::to_string(col_tree.w) + " of " + std::to_string(total);
	}
	const int rest = col_list.w + col_detail.w;
	if (std::abs(col_list.w * 100 - rest * Mui_window::list_pct) > tol * 100) {
		out += " list " + std::to_string(col_list.w) + " of " + std::to_string(rest);
	}
	// Rows as high as a control.
	Image_window* iwin = gwin->get_win();
	const float   s    = Mui_theme::ui_scale(iwin->get_display_width(), iwin->get_display_height(), Mui::menu_scale());
	const auto    th   = Gump_theme::current();
	const int     want = th ? std::max(1, static_cast<int>(std::lround(th->metrics.control_h * s))) : 0;
	if (th && std::abs(col_row_h * skin_k - want) > skin_k) {
		out += " row " + std::to_string(col_row_h * skin_k) + " vs control " + std::to_string(want);
	}
	why = out.empty() ? "tree " + std::to_string(col_tree.w) + " list " + std::to_string(col_list.w) + " detail "
								+ std::to_string(col_detail.w) + " row " + std::to_string(col_row_h * skin_k)
					  : out;
	return out.empty();
}

bool Container_list_gump::layout_inside(std::string& why) const {
	if (!themed || col_tree.w <= 0 || !skin || !last_frame || win_w <= 0) {
		why = "not themed";
		return false;
	}
	const TileRect window(x, y, win_w, win_h);
	auto           inside = [&](const TileRect& r) {
        return r.w > 0 && r.x >= window.x && r.y >= window.y && r.x + r.w <= window.x + window.w
               && r.y + r.h <= window.y + window.h;
	};
	auto rect_text = [](const TileRect& r) {
		return std::to_string(r.x) + "," + std::to_string(r.y) + "+" + std::to_string(r.w) + "x" + std::to_string(r.h);
	};
	std::string out;
	auto        check = [&](const char* what, const TileRect& r) {
        if (!inside(r)) {
            out += std::string(" ") + what + " " + rect_text(r);
        }
	};
	// The painted frame is the window (its outline may round out by a game pixel each side).
	const TileRect frame = skin->to_game(last_frame->frame);
	if (std::abs(frame.x - window.x) > 1 || std::abs(frame.y - window.y) > 1 || std::abs(frame.w - window.w) > 2
		|| std::abs(frame.h - window.h) > 2) {
		out += " frame " + rect_text(frame);
	}
	if (!skin->layers_match()) {
		out += " frame layer not the window's size";
	}
	check("title", skin->to_game(last_frame->title));
	check("close", close_rect);
	check("tree", TileRect(x + col_tree.x, y + col_tree.y, col_tree.w, col_tree.h));
	check("list", TileRect(x + col_list.x, y + col_list.y, col_list.w, col_list.h));
	check("detail", TileRect(x + col_detail.x, y + col_detail.y, col_detail.w, col_detail.h));
	check("list widget", list->get_rect());
	const TileRect pic = picture_body_rect();
	if (!(pic.x + pic.w <= window.x || pic.x >= window.x + window.w || pic.y + pic.h <= window.y || pic.y >= window.y + window.h)) {
		out += " picture " + rect_text(pic) + " meets window";
	}
	why = out.empty() ? "window " + rect_text(window) + " picture " + rect_text(pic)
					  : "window " + rect_text(window) + ", out:" + out;
	return out.empty();
}

int Container_list_gump::list_count() const {
	return list->get_count();
}

bool Container_list_gump::paging_text_shown() const {
	return list->count_line_shown();
}

// Does a press where an arrow was reach it (it must not when themed)?
bool Container_list_gump::arrows_reachable() {
	for (Gump_widget* w : {nav_prev, nav_next}) {
		if (w) {
			const TileRect r = w->get_rect();
			if (on_button(r.x + r.w / 2, r.y + r.h / 2) == w) {
				return true;
			}
		}
	}
	return false;
}

// Are there more rows than fit, so that the scroll controls have something to scroll?
bool Container_list_gump::list_scrolls() const {
	return list->get_count() > list->get_rows();
}

bool Container_list_gump::picture_centres_y(int& picture_cy, int& window_cy) const {
	const Shape_frame* frame = get_shape();
	if (!themed || !frame || win_h <= 0) {
		return false;
	}
	picture_cy = y + pic_y - frame->get_yabove() + frame->get_height() / 2;
	window_cy  = y + win_h / 2;
	return true;
}

bool Container_list_gump::picture_rects(TileRect& body, TileRect& window) const {
	if (!themed || win_w <= 0) {
		return false;
	}
	body   = picture_body_rect();
	window = TileRect(x, y, win_w, win_h);
	return true;
}

/*
 *  Scrolling: the wheel anywhere on the gump scrolls the list.
 */

bool Container_list_gump::mousewheel_up(int mx, int my) {
	if (themed && TileRect(x + col_tree.x, y + col_tree.y, col_tree.w, col_tree.h).has_point(mx, my)) {
		tree_scroll = std::max(0, tree_scroll - 8 * skin_k);
		gwin->set_all_dirty();
		return true;
	}
	if (SDL_GetModState() & SDL_KMOD_ALT) {
		list->page_up();
	} else {
		list->line_up();
	}
	return true;
}

bool Container_list_gump::mousewheel_down(int mx, int my) {
	if (themed && TileRect(x + col_tree.x, y + col_tree.y, col_tree.w, col_tree.h).has_point(mx, my)) {
		tree_scroll += 8 * skin_k;    // Clamped when painted.
		gwin->set_all_dirty();
		return true;
	}
	if (SDL_GetModState() & SDL_KMOD_ALT) {
		list->page_down();
	} else {
		list->line_down();
	}
	return true;
}

/*
 *  Could the arrows step into this object?  Only if double-clicking it
 *  would open a plain container gump (the checks of
 *  Container_game_object::show_gump and Gump_manager::add_gump) that may
 *  be shown as a list.
 */

bool Container_list_gump::can_step_into(Game_object* obj) {
	if (!obj->as_container() || obj->as_actor()) {
		return false;
	}
	const Shape_info& inf = obj->get_info();
	if (inf.has_object_flag(obj->get_framenum(), inf.has_quality() ? obj->get_quality() : -1, Frame_flags::fp_force_usecode)) {
		return false;    // Locked, or usecode decides.
	}
	const int gump = inf.get_gump_shape();
	if (gump < 0 || Dynamic_container_gump::has_config(gump) || Gump_info::get_list_layout(gump).off) {
		return false;
	}
	for (const char* special : {"gumps/spellbook", "gumps/jawbone", "gumps/statsdisplay", "gumps/spell_scroll"}) {
		if (gump == game->get_shape(special)) {
			return false;
		}
	}
	return true;
}

// The containers inside cont, depth-first, in object order.
void Container_list_gump::collect_nested(Container_game_object* cont, std::vector<Container_game_object*>& out) {
	Object_iterator next(cont->get_objects());
	Game_object*    obj;
	while ((obj = next.get_next()) != nullptr) {
		if (can_step_into(obj)) {
			Container_game_object* inner = obj->as_container();
			out.push_back(inner);
			collect_nested(inner, out);
		}
	}
}

void Container_list_gump::prev_container() {
	step(-1);
}

void Container_list_gump::next_container() {
	step(1);
}

/*
 *  Step through the gump's own container followed by the containers
 *  inside it.  The ends stop.  If the shown container is no longer
 *  among them, go back to the gump's own.
 */

void Container_list_gump::step(int delta) {
	const auto             locked = root.lock();
	Container_game_object* top    = locked ? locked->as_container() : nullptr;
	if (!top) {
		return;
	}
	std::vector<Container_game_object*> nested{top};
	collect_nested(top, nested);
	const auto it     = std::find(nested.begin(), nested.end(), container);
	const int  last   = static_cast<int>(nested.size()) - 1;
	const int  target = it == nested.end() ? 0 : std::clamp(static_cast<int>(it - nested.begin()) + delta, 0, last);
	if (nested[target] != container) {
		show_container(nested[target]);
	}
}

/*
 *  Show another container: its contents, title and picture.  The
 *  background and the layout stay as they are.
 */

void Container_list_gump::show_container(Container_game_object* cont) {
	gwin->add_dirty(get_dirty());
	container = cont;
	set_shape(cont->get_info().get_gump_shape(), 0);
	set_picture();
	picture_hit = nullptr;
	list->reset();
	gwin->set_all_dirty();
}

bool Container_list_gump::pad_navigable() const {
	return themable() && Gump_theme::current() != nullptr;
}
