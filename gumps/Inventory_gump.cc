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

#include "Inventory_gump.h"

#include "Configuration.h"
#include "Gump_manager.h"
#include "Gump_skin.h"
#include "Mui_font.h"
#include "Mui_router.h"
#include "Mui_widgets.h"
#include "actors.h"
#include "cheat.h"
#include "contain.h"
#include "gamewin.h"
#include "ibuf8.h"
#include "ignore_unused_variable_warning.h"
#include "imagewin/imagewin.h"
#include "items.h"
#include "mouse.h"
#include "npcdollinf.h"
#include "paths.h"
#include "shapeid.h"
#include "shapeinf.h"
#include "weaponinf.h"

#ifdef __GNUC__
#	pragma GCC diagnostic push
#	pragma GCC diagnostic ignored "-Wold-style-cast"
#	pragma GCC diagnostic ignored "-Wzero-as-null-pointer-constant"
#	if !defined(__llvm__) && !defined(__clang__)
#		pragma GCC diagnostic ignored "-Wuseless-cast"
#	endif
#endif    // __GNUC__
#include <SDL3/SDL_keyboard.h>
#include <SDL3/SDL_timer.h>
#ifdef __GNUC__
#	pragma GCC diagnostic pop
#endif    // __GNUC__

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace {
	// The grid of the list part, in reference pixels (the sidebar is left of it).
	constexpr float ref_w = 560;
	constexpr float ref_h = 420;
	constexpr float side_min = 190;
	constexpr float side_max = 360;
	constexpr float side_top = 44;

	constexpr float row_h       = 24;
	constexpr float strip_h     = 28;
	constexpr float rows_x      = 8;
	constexpr float rows_y      = 84;
	constexpr float rows_w      = 544;
	constexpr float rows_bottom = 356;
	constexpr float popup_w     = 196;
	constexpr float popup_entry = 20;
	constexpr int   popup_max   = 7;
	constexpr float party_y     = 366;
	constexpr int   page_rows   = 8;

	// The columns of a row, from the left edge of the panel.
	constexpr float col_item  = 34;
	constexpr float col_qty   = 300;
	constexpr float col_wt    = 336;
	constexpr float col_who   = 372;
	constexpr float col_where = 440;

	std::string msg(unsigned id, const char* fallback);

	// The open nodes and selection of the tree per Group by, kept for the session.
	Mui_tree_state g_tree_state[3];

	std::string group_label(Inv_group g) {
		switch (g) {
		case Inv_group::item:
			return msg(0x1069, "Item");
		case Inv_group::container:
			return msg(0x106A, "Container");
		default:
			return msg(0x1068, "Companion");
		}
	}

	std::string group_button_text(Inv_group g) {
		return msg(0x1078, "Group by:") + " " + group_label(g) + " v";
	}

	Mui_tree_node to_tree_node(const Inv_node& n) {
		Mui_tree_node t;
		t.id    = n.id;
		t.label = n.label;
		t.count = n.count;
		for (const Inv_node& c : n.children) {
			t.children.push_back(to_tree_node(c));
		}
		return t;
	}

	void signature(const std::vector<Inv_node>& nodes, std::string& out) {
		for (const Inv_node& n : nodes) {
			out += n.id + '\t' + n.label + '\t' + std::to_string(n.count) + '{';
			signature(n.children, out);
			out += '}';
		}
	}

	// Where the position of the window is kept for the session.
	bool g_have_position = false;
	int  g_pos_x         = 0;
	int  g_pos_y         = 0;

	std::string msg(unsigned id, const char* fallback) {
		const char* text = get_text_msg(id - msg_file_start);
		return text && *text ? text : fallback;
	}

	std::string weight_text(int tenths) {
		char buf[32];
		snprintf(buf, sizeof(buf), "%d.%d", tenths / 10, tenths % 10);
		return buf;
	}

	std::string member_name(const Actor* a) {
		if (!a) {
			return std::string();
		}
		std::string n = a->get_npc_name();
		return n.empty() ? a->get_name() : n;
	}

	std::string fail_text(Inv_fail why) {
		switch (why) {
		case Inv_fail::too_heavy:
			return msg(0xE70, "Too heavy to carry.");
		case Inv_fail::no_room:
			return msg(0xE71, "No room there.");
		case Inv_fail::out_of_range:
			return msg(0xE72, "Out of reach.");
		case Inv_fail::not_wearable:
			return msg(0xE73, "It cannot be worn.");
		case Inv_fail::slot_busy:
			return msg(0xE74, "Its slot is taken.");
		case Inv_fail::already_ready:
			return msg(0xE75, "Already readied.");
		case Inv_fail::not_allowed:
			return msg(0xE76, "It cannot go there.");
		case Inv_fail::cannot_act:
			return msg(0xE77, "You cannot act now.");
		case Inv_fail::not_found:
			return msg(0xE78, "Item not found.");
		default:
			return std::string();
		}
	}

	// The Modern theme for the screens when the menu style is classic.
	std::shared_ptr<const Mui_theme> screen_theme() {
		auto theme = Gump_theme::current();
		return theme ? theme : Gump_theme::modern();
	}

	// The portrait of a party member: the head of its paperdoll, else nothing.
	ShapeID portrait_of(Actor* a) {
		const Paperdoll_npc* npcinfo = a->get_info().get_npc_paperdoll();
		if (!npcinfo) {
			npcinfo = ShapeID::get_info(a->get_sexed_coloured_shape()).get_npc_paperdoll();
		}
		if (!npcinfo) {
			npcinfo = ShapeID::get_info(a->get_shape_real()).get_npc_paperdoll_safe(a->get_type_flag(Actor::tf_sex));
		}
		if (!npcinfo) {
			return ShapeID(-1, 0, SF_PAPERDOL_VGA);
		}
		return ShapeID(npcinfo->get_head_shape(), npcinfo->get_head_frame(), SF_PAPERDOL_VGA);
	}

	bool is_equipment(Inv_tab tab) {
		return tab == Inv_tab::weapons || tab == Inv_tab::armour || tab == Inv_tab::ammo;
	}

	// A row's line in the Where column.
	std::string where_text(const Inv_row& row) {
		if (row.slot >= 0) {
			return msg(0xE64, "readied");
		}
		if (row.depth == 0 || !row.parent) {
			return msg(0xE65, "carried");
		}
		std::string out = row.parent->get_name();
		if (row.depth >= 2) {
			if (Game_object* up = row.parent->get_owner(); up && !up->as_actor()) {
				out += " > " + up->get_name();
			}
		}
		return out;
	}
}    // namespace

/*
 *  The widget that takes the presses on the screen's own controls.
 */

Inv_hit_widget::Inv_hit_widget(Inventory_gump* owner) : Gump_widget(owner, -1, 0, 0), gump(owner) {}

bool Inv_hit_widget::mouse_down(int mx, int my, MouseButton button) {
	if (button != MouseButton::Left) {
		return false;
	}
	const Inventory_gump::Hit hit = gump->hit_at(mx, my);
	if (hit.kind == Inventory_gump::Kind::none) {
		return false;
	}
	kind = static_cast<int>(hit.kind);
	arg  = hit.arg;
	return true;
}

bool Inv_hit_widget::mouse_up(int mx, int my, MouseButton button) {
	if (button != MouseButton::Left) {
		return false;
	}
	const Inventory_gump::Hit hit = gump->hit_at(mx, my);
	// A release on the same control is a click.
	if (hit.kind == Inventory_gump::Kind::tree && kind == static_cast<int>(hit.kind)) {
		gump->queue_tree_click(mx, my);    // The tree finds the row and the +/- box itself.
	} else if (static_cast<int>(hit.kind) == kind && hit.arg == arg && kind != 0) {
		gump->queue(hit);
	}
	kind = 0;
	arg  = 0;
	return true;
}

bool Inv_hit_widget::mouse_drag(int mx, int my) {
	ignore_unused_variable_warning(mx, my);
	return true;
}

/*
 *  Create the screen. (initx, inity) < 0: the last place, else the centre.
 */

Inventory_gump::Inventory_gump(int initx, int inity) : Gump(nullptr, initx, inity, -1) {
	handles_kbd = true;
	hit_widget_ = new Inv_hit_widget(this);
	if (g_have_position && initx < 0 && inity < 0) {
		x = g_pos_x;
		y = g_pos_y;
	} else if (initx < 0 || inity < 0) {
		set_pos();
	}
	// config/gameplay/inventory_group_by (Options: Menus & Conversations) is the first grouping.
	std::string group;
	config->value("config/gameplay/inventory_group_by", group, "companion");
	group_ = Inv_groups::from_key(group);
	refresh();
	const std::string sel = g_tree_state[static_cast<int>(group_)].get_selected();
	apply_node(sel.empty() ? std::string("all") : sel);
}

Inventory_gump::~Inventory_gump() {
	remember_position();
	delete hit_widget_;
}

bool Inventory_gump::remembered_position(int& px, int& py) {
	px = g_pos_x;
	py = g_pos_y;
	return g_have_position;
}

void Inventory_gump::remember_position() const {
	g_have_position = true;
	g_pos_x         = x;
	g_pos_y         = y;
}

/*
 *  Geometry. The panel is 560 x 420 reference pixels; a reference pixel is
 *  `ui_scale` display pixels, which is that many over the gump layer's
 *  display pixels per game pixel.
 */

float Inventory_gump::game_scale() const {
	Image_window* iwin = gwin->get_win();
	const float   f    = iwin->get_ui_scale_factor(Image_window::UiLayerGumps);
	const float   s    = Mui_theme::ui_scale(iwin->get_display_width(), iwin->get_display_height(), Mui::menu_scale());
	return std::max(0.2f, f > 0.0f ? s / f : s);
}

float Inventory_gump::total_w() const {
	return side_w_ + ref_w;
}

TileRect Inventory_gump::get_rect() const {
	const float k = game_scale();
	return TileRect(x, y, std::max(1, int(std::lround(total_w() * k))), std::max(1, int(std::lround(ref_h * k))));
}

TileRect Inventory_gump::rect_of(const Ref& r) const {
	return window_rect_of({r.x + side_w_, r.y, r.w, r.h});
}

TileRect Inventory_gump::window_rect_of(const Ref& r) const {
	const TileRect p  = get_rect();
	const float    kx = float(p.w) / total_w();
	const float    ky = float(p.h) / ref_h;
	const int      x0 = p.x + int(std::lround(r.x * kx));
	const int      y0 = p.y + int(std::lround(r.y * ky));
	const int      x1 = p.x + int(std::lround((r.x + r.w) * kx));
	const int      y1 = p.y + int(std::lround((r.y + r.h) * ky));
	return TileRect(x0, y0, x1 - x0, y1 - y0);
}

TileRect Inventory_gump::get_dirty() {
	return get_rect();
}

bool Inventory_gump::has_point(int sx, int sy) const {
	return get_rect().has_point(sx, sy);
}

TileRect Inventory_gump::close_rect() const {
	return rect_of({530, 10, 22, 22});
}

TileRect Inventory_gump::search_rect() const {
	return rect_of({8, 10, 236, 24});
}

// Group by, at the top right before Sort.
TileRect Inventory_gump::group_rect() const {
	return rect_of({250, 10, 202, 24});
}

TileRect Inventory_gump::group_entry_rect(int index) const {
	return rect_of({250, 36 + 22.0f * float(index), 202, 22});
}

// The tree's part of the sidebar, below the title.
TileRect Inventory_gump::side_rect() const {
	return window_rect_of({8, side_top, side_w_ - 14, ref_h - side_top - 8});
}

TileRect Inventory_gump::sort_rect() const {
	return rect_of({458, 10, 66, 24});
}

TileRect Inventory_gump::rows_rect() const {
	return rect_of({rows_x, rows_y, rows_w, rows_bottom - rows_y});
}

int Inventory_gump::tab_count(Inv_tab tab) const {
	const int i = static_cast<int>(tab);
	return i >= 0 && i < Inv_categories::tab_count ? counts_[size_t(i)] : 0;
}

/*
 *  The rows in view, from the first, and the strip under the selected one.
 */

std::vector<Inventory_gump::Vis_row> Inventory_gump::visible_rows() const {
	std::vector<Vis_row> out;
	const int            sel = selected_index();
	float                cy  = rows_y;
	for (int i = top_; i < int(view_.size()); i++) {
		if (cy + row_h > rows_bottom) {
			break;
		}
		Vis_row vr;
		vr.row   = view_[size_t(i)];
		vr.index = i;
		vr.rect  = rect_of({rows_x, cy, rows_w, row_h});
		vr.strip = TileRect(0, 0, 0, 0);
		cy += row_h;
		if (i == sel) {
			if (cy + strip_h <= rows_bottom + 0.5f) {
				vr.strip = rect_of({rows_x, cy, rows_w, strip_h});
			}
			cy += strip_h;
		}
		out.push_back(vr);
	}
	return out;
}

const Inv_row* Inventory_gump::row_at(int mx, int my, int* index) const {
	for (const Vis_row& vr : visible_rows()) {
		if (vr.rect.has_point(mx, my)) {
			if (index) {
				*index = vr.index;
			}
			return vr.row;
		}
	}
	return nullptr;
}

TileRect Inventory_gump::action_rect(Action action, const TileRect& strip) const {
	constexpr static float widths[] = {78, 64, 68, 40, 44, 56};
	const int              n        = static_cast<int>(action);
	float                  cx       = col_item;
	for (int i = 0; i < n; i++) {
		cx += widths[i] + 4;
	}
	// Reference coordinates of the strip's top-left from its game rectangle.
	const TileRect p  = get_rect();
	const float    ky = float(p.h) / ref_h;
	const float    sy = float(strip.y - p.y) / ky;
	return rect_of({cx, sy + 4, widths[n], 20});
}

std::vector<TileRect> Inventory_gump::portrait_rects() const {
	std::vector<TileRect> out;
	const int             n = int(model_.members().size());
	if (n <= 0) {
		return out;
	}
	if (n <= 4) {
		for (int i = 0; i < n; i++) {
			out.push_back(rect_of({8.0f + 136.0f * float(i) + 4, party_y + 2, 40, 40}));
		}
	} else {
		const float slot = rows_w / float(n);
		for (int i = 0; i < n; i++) {
			out.push_back(rect_of({8.0f + slot * float(i) + (slot - 36) / 2, party_y, 36, 36}));
		}
	}
	return out;
}

int Inventory_gump::member_at(int mx, int my) const {
	const auto rects = portrait_rects();
	const int  n     = int(model_.members().size());
	for (int i = 0; i < int(rects.size()); i++) {
		// The whole slot takes a drop, not just the face.
		TileRect slot = rects[size_t(i)];
		if (n <= 4) {
			slot = rect_of({8.0f + 136.0f * float(i), party_y, 136, 52});
		} else {
			slot = rect_of({8.0f + rows_w / float(n) * float(i), party_y, rows_w / float(n), 52});
		}
		if (slot.has_point(mx, my)) {
			return i;
		}
	}
	return -1;
}

int Inventory_gump::popup_visible() const {
	return std::min(popup_max, int(popup_entries_.size()));
}

TileRect Inventory_gump::popup_rect() const {
	const float h  = float(popup_visible()) * popup_entry + 8;
	float       px = col_item;
	float       py = 120;
	for (const Vis_row& vr : visible_rows()) {
		if (vr.strip.w > 0 && vr.row->obj == selected()) {
			const TileRect p   = get_rect();
			const TileRect btn = action_rect(popup_, vr.strip);
			const float    kx  = float(p.w) / total_w();
			const float    ky  = float(p.h) / ref_h;
			px                 = float(btn.x - p.x) / kx - side_w_;
			py                 = float(btn.y + btn.h - p.y) / ky + 2;
			if (py + h > ref_h - 4) {
				py = float(btn.y - p.y) / ky - h - 2;
			}
			break;
		}
	}
	px = std::min(px, ref_w - popup_w - 4);
	return rect_of({px, std::max(8.0f, py), popup_w, h});
}

TileRect Inventory_gump::popup_entry_rect(int index) const {
	const TileRect pr = popup_rect();
	const TileRect p  = get_rect();
	const float    kx = float(p.w) / total_w();
	const float    ky = float(p.h) / ref_h;
	const float    px = float(pr.x - p.x) / kx - side_w_;
	const float    py = float(pr.y - p.y) / ky;
	return rect_of({px + 4, py + 4 + float(index - popup_top_) * popup_entry, popup_w - 8, popup_entry});
}

/*
 *  What is under a point.
 */

Inventory_gump::Hit Inventory_gump::hit_at(int mx, int my) const {
	if (popup_open()) {
		const int shown = popup_visible();
		for (int i = popup_top_; i < popup_top_ + shown && i < int(popup_entries_.size()); i++) {
			if (popup_entry_rect(i).has_point(mx, my)) {
				return {Kind::popup, i};
			}
		}
		if (popup_rect().has_point(mx, my)) {
			return {Kind::popup, -1};    // Inside, between entries: stay open.
		}
	}
	if (group_open_) {
		for (int i = 0; i < 3; i++) {
			if (group_entry_rect(i).has_point(mx, my)) {
				return {Kind::group_entry, i};
			}
		}
	}
	if (close_rect().has_point(mx, my)) {
		return {Kind::close, 0};
	}
	if (search_rect().has_point(mx, my)) {
		return {Kind::search, 0};
	}
	if (group_rect().has_point(mx, my)) {
		return {Kind::group, 0};
	}
	if (sort_rect().has_point(mx, my)) {
		return {Kind::sort, 0};
	}
	// A row of the tree (the empty part of the sidebar drags the window).
	if (side_rect().has_point(mx, my)) {
		int tx;
		int ty;
		if (to_tree(mx, my, tx, ty) && tree_->rect.has_point(tx, ty)) {
			return {Kind::tree, 0};
		}
	}
	const Inv_row* sel = row_of_selection();
	if (sel) {
		for (const Vis_row& vr : visible_rows()) {
			if (vr.strip.w > 0 && vr.row == sel) {
				for (int a = 0; a < static_cast<int>(Action::count_); a++) {
					if (action_rect(Action(a), vr.strip).has_point(mx, my) && action_enabled(Action(a), *sel)) {
						return {Kind::action, a};
					}
				}
			}
		}
	}
	const int member = member_at(mx, my);
	if (member >= 0) {
		return {Kind::portrait, member};
	}
	return {};
}

bool Inventory_gump::hit_centre(Hit hit, int& gx, int& gy) const {
	TileRect r(0, 0, 0, 0);
	switch (hit.kind) {
	case Kind::close:
		r = close_rect();
		break;
	case Kind::search:
		r = search_rect();
		break;
	case Kind::group:
		r = group_rect();
		break;
	case Kind::group_entry:
		if (group_open_ && hit.arg >= 0 && hit.arg < 3) {
			r = group_entry_rect(hit.arg);
		}
		break;
	case Kind::sort:
		r = sort_rect();
		break;
	case Kind::tab:
		// A tab is the category's node of the tree (Group by Item).
		return hit.arg == 0 ? tree_centre("all", false, gx, gy)
							: tree_centre(std::string("t") + Inv_categories::key(Inv_tab(hit.arg)), false, gx, gy);
	case Kind::action:
		for (const Vis_row& vr : visible_rows()) {
			if (vr.strip.w > 0 && vr.row->obj == selected()) {
				r = action_rect(Action(hit.arg), vr.strip);
			}
		}
		break;
	case Kind::popup:
		if (popup_open() && hit.arg >= popup_top_ && hit.arg < popup_top_ + popup_visible()) {
			r = popup_entry_rect(hit.arg);
		}
		break;
	case Kind::portrait: {
		const auto rects = portrait_rects();
		if (hit.arg >= 0 && hit.arg < int(rects.size())) {
			r = rects[size_t(hit.arg)];
		}
		break;
	}
	default:
		break;
	}
	if (r.w <= 0 || r.h <= 0) {
		return false;
	}
	gx = r.x + r.w / 2;
	gy = r.y + r.h / 2;
	return true;
}

bool Inventory_gump::row_centre(const Game_object* obj, int& gx, int& gy) const {
	for (const Vis_row& vr : visible_rows()) {
		if (vr.row->obj == obj) {
			gx = vr.rect.x + vr.rect.w / 3;
			gy = vr.rect.y + vr.rect.h / 2;
			return true;
		}
	}
	return false;
}

bool Inventory_gump::portrait_centre(const Actor* member, int& gx, int& gy) const {
	for (int i = 0; i < int(model_.members().size()); i++) {
		if (model_.members()[size_t(i)].actor == member) {
			return hit_centre({Kind::portrait, i}, gx, gy);
		}
	}
	return false;
}

/*
 *  The model: the party's items, filtered and sorted.
 */

void Inventory_gump::refresh() {
	model_.collect();
	Inv_filter filter;
	filter.member_npc = member_npc_;
	filter.tab        = tab_;
	filter.search     = search_;
	filter.carried_only = carried_only_;
	if (const auto bag = bag_filter_.lock()) {
		filter.bag = bag->as_container();
	}
	view_ = model_.view(filter, sort_, descending_);
	rebuild_tree();
	// The tab counts follow the other filters.
	for (int i = 0; i < Inv_categories::tab_count; i++) {
		counts_[size_t(i)] = model_.count(filter, Inv_tab(i));
	}
	if (selected_.expired() || selected_index() < 0) {
		// Keep a selection only while it is among the rows.
		if (!selected_.expired() && selected_index() < 0) {
			selected_.reset();
		}
	}
	const int last = std::max(0, int(view_.size()) - 1);
	top_           = std::clamp(top_, 0, last);
	if (!status_.empty() && SDL_GetTicks() > status_until_) {
		status_.clear();
	}
}

/*
 *  The sidebar tree. It is rebuilt when what it shows changed (items moved,
 *  the search, the grouping); its open nodes and selection are kept for the
 *  session per grouping. The window widens to its longest label.
 */

void Inventory_gump::rebuild_tree() {
	Inv_filter base;
	base.search                       = search_;
	const std::vector<Inv_node> nodes = model_.tree(group_, base, msg(0x1079, "Everything"), msg(0x107A, "Carried, not in a bag"));
	std::string                 sig   = std::to_string(static_cast<int>(group_)) + '|';
	signature(nodes, sig);
	if (tree_ && sig == tree_sig_) {
		return;
	}
	tree_sig_ = sig;
	std::vector<Mui_tree_node> tnodes;
	tnodes.reserve(nodes.size());
	for (const Inv_node& n : nodes) {
		tnodes.push_back(to_tree_node(n));
	}
	Mui_tree_state& saved = g_tree_state[static_cast<int>(group_)];
	tree_                 = std::make_unique<Mui_tree>("inv.tree", std::move(tnodes), [this](const std::string& id) {
        pending_node_ = id;
    });
	tree_->state          = saved;
	tree_->state.set_selected(node_);
	tree_->on_toggle = [this] {
		g_tree_state[static_cast<int>(group_)] = tree_->state;
		gwin->set_all_dirty();
	};
	// The width: the longest label at its depth with its box, count and
	// padding, as Mui_tree lays a row out, in reference pixels.
	const auto    theme = screen_theme();
	Image_window* iwin  = gwin->get_win();
	const float   s     = Mui_theme::ui_scale(iwin->get_display_width(), iwin->get_display_height(), Mui::menu_scale());
	float         need  = side_min;
	if (theme && s > 0) {
		const auto&          m    = theme->metrics;
		const Mui_text_font* body = Mui_fonts::get().pick(
				theme->font(Mui_font_role::body).face, int(std::lround(theme->font(Mui_font_role::body).px * s)));
		const Mui_text_font* small = Mui_fonts::get().pick(
				theme->font(Mui_font_role::small).face, int(std::lround(theme->font(Mui_font_role::small).px * s)));
		const float                                            row  = m.control_h;
		const float                                            ind  = m.indent * 0.75f;
		const float                                            box  = std::max(8.0f / s, row / 2);
		const float                                            pad  = std::max(2.0f / s, ind / 4);
		std::function<void(const std::vector<Inv_node>&, int)> walk = [&](const std::vector<Inv_node>& list, int depth) {
			for (const Inv_node& n : list) {
				const float lw = body ? float(body->width(n.label)) / s : 0;
				const float cw = small ? float(small->width(std::to_string(n.count))) / s : 0;
				need           = std::max(need, 4 * pad + float(depth) * ind + box + lw + cw + 6 + 14);
				walk(n.children, depth + 1);
			}
		};
		walk(nodes, 0);
	}
	const float w = std::min(side_max, std::ceil(need));
	if (w > side_w_) {
		// Only grows while the window is open, so it does not jump about.
		side_w_ = w;
		gwin->set_all_dirty();
	}
}

void Inventory_gump::apply_node(const std::string& id) {
	Inv_filter f;
	if (!model_.node_filter(id, f)) {
		return;
	}
	node_         = id;
	member_npc_   = f.member_npc;
	tab_          = f.tab;
	carried_only_ = f.carried_only;
	if (f.bag) {
		bag_filter_ = f.bag->weak_from_this();
	} else {
		bag_filter_.reset();
	}
	top_ = 0;
	close_popup();
	g_tree_state[static_cast<int>(group_)].set_selected(id);
	refresh();
	if (tree_) {
		tree_->state.set_selected(id);
	}
	gwin->set_all_dirty();
}

// Show a filter that was set some other way as the matching node, if there is one.
void Inventory_gump::sync_tree(const std::string& id) {
	if (!tree_) {
		return;
	}
	if (tree_->has_node(id)) {
		node_ = id;
		tree_->reveal(id);
		tree_->state.set_selected(id);
	} else {
		node_.clear();
		tree_->state.set_selected(std::string());
	}
	g_tree_state[static_cast<int>(group_)] = tree_->state;
}

bool Inventory_gump::select_node(const std::string& id) {
	refresh();
	if (!tree_ || !tree_->has_node(id)) {
		return false;
	}
	tree_->reveal(id);
	g_tree_state[static_cast<int>(group_)] = tree_->state;
	apply_node(id);
	return true;
}

void Inventory_gump::set_group(Inv_group group) {
	group_open_ = false;
	if (group == group_) {
		return;
	}
	group_       = group;
	tree_scroll_ = 0;
	tree_.reset();
	refresh();
	const std::string sel = g_tree_state[static_cast<int>(group_)].get_selected();
	apply_node(sel.empty() || !tree_ || !tree_->has_node(sel) ? std::string("all") : sel);
}

std::string Inventory_gump::node_label() const {
	if (node_.empty() || !tree_) {
		return Inv_categories::label(tab_);
	}
	// The path of the node: "Shamino > Backpack > Bag".
	std::string                                                                out;
	std::function<bool(const std::vector<Mui_tree_node>&, const std::string&)> find
			= [&](const std::vector<Mui_tree_node>& list, const std::string& path) {
				  for (const Mui_tree_node& n : list) {
					  const std::string here = path.empty() ? n.label : path + " > " + n.label;
					  if (n.id == node_) {
						  out = here;
						  return true;
					  }
					  if (find(n.children, here)) {
						  return true;
					  }
				  }
				  return false;
			  };
	find(tree_->get_nodes(), std::string());
	return out;
}

// Game coordinates to the skin pixels the tree is laid out in.
bool Inventory_gump::to_tree(int mx, int my, int& tx, int& ty) const {
	if (!tree_ || !skin || last_ks_ <= 0) {
		return false;
	}
	const TileRect r = skin->to_skin(TileRect(mx, my, 1, 1));
	tx               = r.x;
	ty               = r.y;
	return true;
}

bool Inventory_gump::tree_centre(const std::string& id, bool box, int& gx, int& gy) const {
	TileRect r;
	if (!tree_ || !skin || last_ks_ <= 0 || !tree_->has_node(id)) {
		return false;
	}
	if (!const_cast<Mui_tree*>(tree_.get())->find_part(tree_->id + "." + id + (box ? ".box" : ""), r)) {
		return false;
	}
	const TileRect area = skin->to_skin(side_rect());
	if (r.y < area.y || r.y + r.h > area.y + area.h) {
		return false;    // Scrolled out of the sidebar.
	}
	const TileRect g = skin->to_game(r);
	gx               = g.x + g.w / 2;
	gy               = g.y + g.h / 2;
	return true;
}

void Inventory_gump::queue_tree_click(int mx, int my) {
	tree_clicks_.emplace_back(mx, my);
}

bool Inventory_gump::labels_fit(std::string& why) const {
	const auto theme = screen_theme();
	if (!tree_ || !theme || last_ks_ <= 0 || last_tree_w_ <= 0) {
		why = "not painted yet";
		return false;
	}
	// As Mui_tree lays a row out, with the painter the skin used.
	const float          ks   = last_ks_;
	const auto&          m    = theme->metrics;
	const Mui_text_font* body = Mui_fonts::get().pick(
			theme->font(Mui_font_role::body).face, int(std::lround(theme->font(Mui_font_role::body).px * ks)));
	const Mui_text_font* small = Mui_fonts::get().pick(
			theme->font(Mui_font_role::small).face, int(std::lround(theme->font(Mui_font_role::small).px * ks)));
	auto px = [&](float ref) {
		return ref <= 0 ? 0 : std::max(1, int(std::lround(ref * ks)));
	};
	const int                                                   row  = px(m.control_h);
	const int                                                   ind  = px(m.indent * 0.75f);
	const int                                                   box  = std::max(8, row / 2);
	const int                                                   pad  = std::max(2, ind / 4);
	bool                                                        ok   = true;
	std::function<void(const std::vector<Mui_tree_node>&, int)> walk = [&](const std::vector<Mui_tree_node>& list, int depth) {
		for (const Mui_tree_node& n : list) {
			if (!ok) {
				return;
			}
			const int lw   = body ? body->width(n.label) : 0;
			const int cw   = n.count >= 0 && small ? small->width(std::to_string(n.count)) + pad : 0;
			const int need = pad + depth * ind + box + pad + lw + pad + cw;
			if (need > last_tree_w_) {
				ok  = false;
				why = "tree label \"" + n.label + "\" needs " + std::to_string(need) + " of " + std::to_string(last_tree_w_);
			}
			walk(n.children, depth + 1);
		}
	};
	walk(tree_->get_nodes(), 0);
	if (!ok) {
		return false;
	}
	// The Group by button: body text at 12 reference pixels inside its plate.
	const Mui_text_font* f12 = Mui_fonts::get().pick(theme->font(Mui_font_role::body).face, std::max(1, int(std::lround(12 * ks))));
	for (int g = 0; g < 3 && f12; g++) {
		const int need  = f12->width(group_button_text(Inv_group(g)));
		const int avail = int(std::lround(202 * ks)) - 2 * px(4);
		if (need > avail) {
			why = "Group by label \"" + group_button_text(Inv_group(g)) + "\" needs " + std::to_string(need) + " of "
				  + std::to_string(avail);
			return false;
		}
	}
	return true;
}

int Inventory_gump::selected_index() const {
	const auto sel = selected_.lock();
	if (!sel) {
		return -1;
	}
	for (int i = 0; i < int(view_.size()); i++) {
		if (view_[size_t(i)]->obj == sel.get()) {
			return i;
		}
	}
	return -1;
}

Game_object* Inventory_gump::selected() const {
	const auto sel = selected_.lock();
	return sel.get();
}

const Inv_row* Inventory_gump::row_of_selection() const {
	const int i = selected_index();
	return i >= 0 ? view_[size_t(i)] : nullptr;
}

void Inventory_gump::select(Game_object* obj) {
	if (obj) {
		selected_ = obj->weak_from_this();
		refresh();
		ensure_visible();
	} else {
		selected_.reset();
	}
	close_popup();
	gwin->set_all_dirty();
}

// Scroll so the selected row and its action strip are in the window.
void Inventory_gump::ensure_visible() {
	const int sel = selected_index();
	if (sel < 0) {
		return;
	}
	const int fit = int((rows_bottom - rows_y - strip_h) / row_h);
	if (sel < top_) {
		top_ = sel;
	} else if (sel >= top_ + fit) {
		top_ = sel - fit + 1;
	}
	top_ = std::max(0, top_);
}

void Inventory_gump::move_selection(int delta) {
	if (view_.empty()) {
		return;
	}
	const int cur  = selected_index();
	const int next = cur < 0 ? (delta > 0 ? 0 : int(view_.size()) - 1) : std::clamp(cur + delta, 0, int(view_.size()) - 1);
	select(view_[size_t(next)]->obj);
}

// The node that shows exactly the filter now, or none.
static std::string node_for(int member, const Game_object* bag, Inv_tab tab, bool carried) {
	const int set = (member >= 0) + (bag != nullptr) + (tab != Inv_tab::all) + carried;
	if (set == 0) {
		return "all";
	}
	if (set > 1) {
		return std::string();
	}
	if (member >= 0) {
		return Inv_model::member_node_id(member);
	}
	if (bag) {
		return Inv_model::bag_node_id(bag);
	}
	if (carried) {
		return "carried";
	}
	return std::string("t") + Inv_categories::key(tab);
}

void Inventory_gump::set_tab(Inv_tab tab) {
	tab_ = tab;
	top_ = 0;
	close_popup();
	refresh();
	sync_tree(node_for(member_npc_, get_bag_filter(), tab_, carried_only_));
	gwin->set_all_dirty();
}

void Inventory_gump::set_member(int npc) {
	member_npc_ = npc;
	top_        = 0;
	close_popup();
	refresh();
	sync_tree(node_for(member_npc_, get_bag_filter(), tab_, carried_only_));
	gwin->set_all_dirty();
}

void Inventory_gump::set_sort(Inv_sort sort, bool descending) {
	sort_       = sort;
	descending_ = descending;
	refresh();
	gwin->set_all_dirty();
}

void Inventory_gump::set_search(const std::string& text) {
	search_ = text;
	top_    = 0;
	refresh();
	gwin->set_all_dirty();
}

void Inventory_gump::set_bag_filter(Container_game_object* bag) {
	if (bag) {
		bag_filter_ = bag->weak_from_this();
	} else {
		bag_filter_.reset();
	}
	top_ = 0;
	refresh();
	sync_tree(node_for(member_npc_, get_bag_filter(), tab_, carried_only_));
	gwin->set_all_dirty();
}

void Inventory_gump::set_status(const std::string& text) {
	status_       = text;
	status_until_ = SDL_GetTicks() + 4000;
	gwin->set_all_dirty();
}

/*
 *  Actions.
 */

bool Inventory_gump::action_enabled(Action action, const Inv_row& row) const {
	switch (action) {
	case Action::ready:
		return !row.is_bag && row.slot < 0 && is_equipment(row.tab);
	case Action::give:
		return model_.members().size() > 1;
	case Action::put_in:
		return !targets_for(Action::put_in).empty();
	default:
		return true;
	}
}

// What the Enter key does for a row: ready equipment, else use it.
bool Inventory_gump::main_action(const Inv_row& row, Action& which) const {
	which = action_enabled(Action::ready, row) ? Action::ready : Action::use;
	return true;
}

std::vector<Inventory_gump::Popup_entry> Inventory_gump::targets_for(Action action) const {
	std::vector<Popup_entry> out;
	const Inv_row*           row = row_of_selection();
	if (!row) {
		return out;
	}
	auto add_member = [&](const Inv_member& m) {
		Popup_entry e;
		e.member = m.actor;
		e.label  = member_name(m.actor);
		out.push_back(e);
	};
	if (action == Action::ready) {
		for (const Inv_member& m : model_.members()) {
			if (m.actor == row->member) {
				add_member(m);
			}
		}
		for (const Inv_member& m : model_.members()) {
			if (m.actor != row->member) {
				add_member(m);
			}
		}
	} else if (action == Action::give) {
		for (const Inv_member& m : model_.members()) {
			if (m.actor != row->member) {
				add_member(m);
			}
		}
	} else if (action == Action::put_in) {
		// Bags of the party, the holder's first; never the item itself, the bag
		// it is in or a bag inside it.
		auto usable = [&](const Inv_row& b) {
			if (!b.is_bag || b.obj == row->obj || b.obj == row->parent) {
				return false;
			}
			for (Game_object* up = b.obj->get_owner(); up; up = up->get_owner()) {
				if (up == row->obj) {
					return false;
				}
			}
			return true;
		};
		for (int pass = 0; pass < 2; pass++) {
			for (const Inv_row& b : model_.rows()) {
				if (usable(b) && (b.member == row->member) == (pass == 0)) {
					Popup_entry e;
					e.bag   = b.obj->as_container();
					e.label = b.name + " (" + member_name(b.member) + ")";
					out.push_back(e);
				}
			}
		}
	}
	return out;
}

void Inventory_gump::open_popup(Action action) {
	popup_entries_ = targets_for(action);
	if (popup_entries_.empty()) {
		popup_ = Action::count_;
		set_status(action == Action::give ? msg(0xE79, "No one to give it to.") : msg(0xE7A, "Nowhere to put it."));
		return;
	}
	popup_     = action;
	popup_top_ = 0;
	gwin->set_all_dirty();
}

void Inventory_gump::close_popup() {
	if (popup_ != Action::count_) {
		popup_ = Action::count_;
		popup_entries_.clear();
		gwin->set_all_dirty();
	}
}

Inv_result Inventory_gump::run_action(Action action, const Popup_entry* entry, int quantity) {
	refresh();
	const Inv_row* row = row_of_selection();
	if (!row) {
		return Inv_result{false, Inv_fail::not_found};
	}
	Game_object*             obj    = row->obj;
	const Game_object_shared keep   = obj->shared_from_this();
	const int                have   = row->quantity;
	Actor*                   holder = row->member;
	Container_game_object*   parent = row->parent;
	if (action == Action::show) {
		if (parent && parent->as_actor()) {
			parent->as_actor()->show_inventory();
		} else if (parent) {
			parent->show_gump();
		}
		return Inv_result{true, Inv_fail::none};
	}
	if (action == Action::use) {
		const Inv_result res = model_.use(obj);
		return res;
	}
	// A stack may be split: ask how many, as dropping one does.
	if (quantity < 0 && have > 1 && (action == Action::give || action == Action::put_in || action == Action::drop)) {
		bool      escaped = false;
		const int q       = gumpman->prompt_for_number(0, have, 1, have, nullptr, &escaped);
		if (escaped || q <= 0) {
			return Inv_result{false, Inv_fail::none};
		}
		quantity = q >= have ? 0 : q;
	} else if (quantity < 0) {
		quantity = 0;
	}
	Inv_result res;
	switch (action) {
	case Action::ready:
		res = model_.ready(obj, entry ? entry->member : holder);
		break;
	case Action::give:
		res = entry && entry->member ? model_.give(obj, entry->member, quantity) : Inv_result{false, Inv_fail::not_allowed};
		break;
	case Action::put_in:
		res = entry && entry->bag ? model_.put_in(obj, entry->bag, quantity) : Inv_result{false, Inv_fail::not_allowed};
		break;
	case Action::drop:
		res = model_.drop(obj, quantity);
		break;
	default:
		break;
	}
	return res;
}

Inv_result Inventory_gump::perform(Action action, int to, int quantity) {
	std::vector<Popup_entry> entries;
	const Popup_entry*       entry = nullptr;
	if (to >= 0) {
		entries = targets_for(action);
		if (to >= int(entries.size())) {
			return Inv_result{false, Inv_fail::not_allowed};
		}
		entry = &entries[size_t(to)];
	}
	close_popup();
	const std::weak_ptr<char> life = model_.life();
	const Inv_result          res  = run_action(action, entry, quantity);
	if (life.expired()) {
		// The action closed this screen (Show on an item of the bag the
		// modern view already shows, or usecode): this gump is gone.
		return res;
	}
	refresh();
	ensure_visible();
	if (!res.ok && res.reason != Inv_fail::none) {
		set_status(fail_text(res.reason));
	}
	gwin->set_all_dirty();
	return res;
}

/*
 *  A click on one of the controls.
 */

void Inventory_gump::queue(Hit hit) {
	pending_.push_back(hit);
}

void Inventory_gump::apply(Hit hit) {
	switch (hit.kind) {
	case Kind::close:
		want_close_ = true;
		break;
	case Kind::search:
		search_focus_ = !search_focus_;
		close_popup();
		break;
	case Kind::member: {
		// Cycle: everyone, then each member in turn.
		const auto& members = model_.members();
		int         next    = -1;
		if (member_npc_ < 0) {
			next = members.empty() ? -1 : members.front().npc;
		} else {
			for (size_t i = 0; i < members.size(); i++) {
				if (members[i].npc == member_npc_) {
					next = i + 1 < members.size() ? members[i + 1].npc : -1;
					break;
				}
			}
		}
		set_member(next);
		break;
	}
	case Kind::sort: {
		// Cycle the key; the same key twice reverses it.
		constexpr static Inv_sort order[] = {Inv_sort::name, Inv_sort::weight, Inv_sort::who, Inv_sort::quantity};
		size_t                    at      = 0;
		for (size_t i = 0; i < 4; i++) {
			if (order[i] == sort_) {
				at = i;
			}
		}
		if (!descending_ && sort_ != Inv_sort::name) {
			set_sort(order[at], true);
		} else if (descending_) {
			set_sort(order[(at + 1) % 4], false);
		} else {
			set_sort(order[(at + 1) % 4], false);
		}
		break;
	}
	case Kind::tab:
		set_tab(Inv_tab(hit.arg));
		break;
	case Kind::group:
		group_open_ = !group_open_;
		close_popup();
		break;
	case Kind::group_entry:
		set_group(Inv_group(std::clamp(hit.arg, 0, 2)));
		break;
	case Kind::action: {
		const Action action = Action(hit.arg);
		if (popup_ == action) {
			close_popup();
		} else if (action == Action::ready || action == Action::give || action == Action::put_in) {
			close_popup();
			open_popup(action);
		} else {
			perform(action);
		}
		break;
	}
	case Kind::popup:
		if (hit.arg >= 0 && popup_open()) {
			const Action action = popup_;
			perform(action, hit.arg);
		}
		break;
	case Kind::portrait:
		if (hit.arg >= 0 && hit.arg < int(model_.members().size())) {
			const int npc = model_.members()[size_t(hit.arg)].npc;
			set_member(member_npc_ == npc ? -1 : npc);
		}
		break;
	default:
		break;
	}
	gwin->set_all_dirty();
}

/*
 *  The gump layer is drawn scaled about its centre, so the window's place on
 *  the display is its centre mapped to the display, plus or minus half its
 *  scaled size. Keep that inside the display (as Gump_manager::add_gump
 *  does for a new gump) when the menu size or the display changes.
 */
bool Inventory_gump::display_offset(int& dx, int& dy) const {
	Image_window* iwin = gwin->get_win();
	const float   f    = iwin->get_ui_scale_factor(Image_window::UiLayerGumps);
	// With the frame round the panel (Gump_skin draws it outside the rect).
	TileRect r = get_rect();
	r.enlarge(4);
	int csx;
	int csy;
	iwin->game_to_screen(r.x + r.w / 2, r.y + r.h / 2, false, csx, csy);
	const float dw    = float(r.w) * f;
	const float dh    = float(r.h) * f;
	const float dispw = float(iwin->get_display_width());
	const float disph = float(iwin->get_display_height());
	auto        fit   = [](float c, float size, float limit) {
        if (size >= limit) {
            return limit / 2.0f;
        }
        return std::clamp(c, size / 2.0f, limit - size / 2.0f);
	};
	const float ncx = fit(float(csx), dw, dispw);
	const float ncy = fit(float(csy), dh, disph);
	dx              = 0;
	dy              = 0;
	if (int(ncx) == csx && int(ncy) == csy) {
		return false;
	}
	int ngx;
	int ngy;
	int ogx;
	int ogy;
	iwin->screen_to_game(int(ncx), int(ncy), false, ngx, ngy);
	iwin->screen_to_game(csx, csy, false, ogx, ogy);
	dx = ngx - ogx;
	dy = ngy - ogy;
	return dx != 0 || dy != 0;
}

bool Inventory_gump::on_display() const {
	int dx;
	int dy;
	return !display_offset(dx, dy);
}

void Inventory_gump::keep_on_screen() {
	int dx;
	int dy;
	if (display_offset(dx, dy)) {
		set_pos(x + dx, y + dy);
		gwin->set_all_dirty();
	}
}

void Inventory_gump::update_gump() {
	if (gwin->get_dragging_gump() != this) {
		keep_on_screen();
	}
	const size_t before = view_.size();
	refresh();
	if (before != view_.size()) {
		gwin->set_all_dirty();
	}
	if (!pending_.empty()) {
		const std::vector<Hit> todo = std::move(pending_);
		pending_.clear();
		const std::weak_ptr<char> life = model_.life();
		for (const Hit& h : todo) {
			apply(h);
			if (life.expired()) {
				return;    // An action closed this screen.
			}
		}
	}
	if (!tree_clicks_.empty()) {
		const auto clicks = std::move(tree_clicks_);
		tree_clicks_.clear();
		for (const auto& [mx, my] : clicks) {
			int tx;
			int ty;
			if (tree_ && to_tree(mx, my, tx, ty)) {
				group_open_ = false;
				tree_->on_mouse_down(tx, ty, 1);
				tree_->on_mouse_up(tx, ty, 1, true);
				g_tree_state[static_cast<int>(group_)] = tree_->state;
				gwin->set_all_dirty();
			}
		}
	}
	if (!pending_node_.empty()) {
		const std::string id = std::move(pending_node_);
		pending_node_.clear();
		apply_node(id);
	}
	if (want_close_) {
		want_close_ = false;
		close();
	}
}

/*
 *  Objects: a row is the real item.
 */

Game_object* Inventory_gump::find_object(int mx, int my) {
	refresh();
	if (popup_open() && popup_rect().has_point(mx, my)) {
		return nullptr;
	}
	const Inv_row* row = row_at(mx, my);
	if (!row) {
		return nullptr;
	}
	owner_member_ = row->member;
	return row->obj;
}

void Inventory_gump::object_pressed(Game_object* obj) {
	select(obj);
}

Game_object* Inventory_gump::get_owner() {
	if (owner_member_) {
		return owner_member_;
	}
	return gwin->get_main_actor();
}

Container_game_object* Inventory_gump::find_actor(int mx, int my) {
	refresh();
	const int m = member_at(mx, my);
	if (m >= 0 && m < int(model_.members().size())) {
		return model_.members()[size_t(m)].actor;
	}
	if (const Inv_row* row = row_at(mx, my)) {
		return row->member;
	}
	// Never null: the engine asks for the owner of any point of a drop.
	if (owner_member_) {
		return owner_member_;
	}
	return gwin->get_main_actor();
}

// Where an item is drawn: in its row's icon cell, else mid-panel.
void Inventory_gump::get_shape_location(const Game_object* obj, int& ox, int& oy) const {
	for (const Vis_row& vr : visible_rows()) {
		if (vr.row->obj == obj) {
			const TileRect cell = rect_of({12, 0, 18, 18});
			ox                  = cell.x + cell.w / 2;
			oy                  = vr.rect.y + vr.rect.h / 2;
			return;
		}
	}
	const TileRect p = get_rect();
	ox               = p.x + p.w / 2;
	oy               = p.y + p.h / 2;
}

TileRect Inventory_gump::get_shape_rect(const Game_object* obj) const {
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
 *  The item is taken out of whoever holds it when a drag starts; remember
 *  where it was so a refused drop puts it back.
 */

void Inventory_gump::remove(Game_object* obj) {
	Container_game_object* parent = obj->get_owner();
	if (parent) {
		origin_parent_ = parent->weak_from_this();
		origin_slot_   = parent->find_readied(obj);
		parent->remove(obj);
	}
	gwin->set_all_dirty();
}

/*
 *  A drop on the panel: a portrait gives the item to that member, a bag row
 *  puts it in the bag (or onto a matching stack), through the same
 *  Actor::add and Game_object::drop that dropping on a classic gump uses.
 *  mx == -2 is the engine putting a refused item back where it came from.
 */

bool Inventory_gump::add(Game_object* obj, int mx, int my, int sx, int sy, bool dont_check, bool combine) {
	ignore_unused_variable_warning(sx, sy);
	if (mx == -2 && my == -2) {
		const auto parent_shared = origin_parent_.lock();
		auto*      parent        = parent_shared ? parent_shared->as_container() : nullptr;
		if (!parent) {
			return false;
		}
		Actor* who = parent->as_actor();
		if (origin_slot_ >= 0 && who && who->add_readied(obj, origin_slot_, false, true, true)) {
			gwin->set_all_dirty();
			return true;
		}
		const bool done = parent->add(obj, dont_check);
		gwin->set_all_dirty();
		return done;
	}
	refresh();
	Actor* avatar    = gwin->get_main_actor();
	auto   reachable = [&](Actor* member) {
        return cheat.in_hack_mover() || member == avatar || Fast_pathfinder_client::is_grabable(avatar, member);
	};
	const int slot = member_at(mx, my);
	if (slot >= 0 && slot < int(model_.members().size())) {
		Actor* member = model_.members()[size_t(slot)].actor;
		if (!reachable(member)) {
			Mouse::mouse()->flash_shape(Mouse::outofrange);
			return false;
		}
		const bool done = member->add(obj, dont_check, combine);
		gwin->set_all_dirty();
		return done;
	}
	if (const Inv_row* row = row_at(mx, my)) {
		Game_object* onto = row->obj;
		if (onto && onto != obj && reachable(row->member)) {
			const bool done = onto->drop(obj);
			gwin->set_all_dirty();
			return done;
		}
	}
	return false;
}

/*
 *  Input.
 */

Gump_widget* Inventory_gump::forward_mouse_down(int mx, int my, MouseButton button) {
	return hit_widget_ && hit_widget_->mouse_down(mx, my, button) ? hit_widget_ : nullptr;
}

bool Inventory_gump::mousewheel_up(int mx, int my) {
	if (side_rect().has_point(mx, my)) {
		tree_scroll_ = std::max(0, tree_scroll_ - std::max(8, int(24 * last_ks_)));
	} else if (popup_open() && popup_rect().has_point(mx, my)) {
		popup_top_ = std::max(0, popup_top_ - 1);
	} else {
		top_ = std::max(0, top_ - 1);
	}
	gwin->set_all_dirty();
	return true;
}

bool Inventory_gump::mousewheel_down(int mx, int my) {
	if (side_rect().has_point(mx, my)) {
		tree_scroll_ += std::max(8, int(24 * last_ks_));    // Clamped when painted.
	} else if (popup_open() && popup_rect().has_point(mx, my)) {
		popup_top_ = std::min(std::max(0, int(popup_entries_.size()) - popup_visible()), popup_top_ + 1);
	} else {
		top_ = std::min(std::max(0, int(view_.size()) - 1), top_ + 1);
	}
	gwin->set_all_dirty();
	return true;
}

bool Inventory_gump::key_down_event(SDL_Keycode chr, SDL_Keycode unicode) {
	const SDL_Keymod mods = SDL_GetModState();
	if ((mods & (SDL_KMOD_CTRL | SDL_KMOD_ALT | SDL_KMOD_GUI)) != 0) {
		if (chr == SDLK_F && (mods & SDL_KMOD_CTRL)) {
			search_focus_ = true;
			gwin->set_all_dirty();
			return true;
		}
		return false;
	}
	if (search_focus_) {
		if (chr == SDLK_ESCAPE || chr == SDLK_RETURN || chr == SDLK_KP_ENTER) {
			if (chr == SDLK_ESCAPE && !search_.empty()) {
				set_search(std::string());
			}
			search_focus_ = false;
			gwin->set_all_dirty();
			return true;
		}
		if (chr == SDLK_BACKSPACE) {
			if (!search_.empty()) {
				std::string text = search_;
				text.pop_back();
				set_search(text);
			}
			return true;
		}
		if (unicode >= 32 && unicode < 256 && unicode != 127) {
			set_search(search_ + char(unicode));
			return true;
		}
	}
	// Shift is for walking: leave those keys to the game.
	if (mods & SDL_KMOD_SHIFT) {
		return false;
	}
	switch (chr) {
	case SDLK_ESCAPE:
		if (group_open_) {
			group_open_ = false;
			gwin->set_all_dirty();
		} else if (popup_open()) {
			close_popup();
		} else {
			want_close_ = true;
		}
		return true;
	case SDLK_UP:
		move_selection(-1);
		return true;
	case SDLK_DOWN:
		move_selection(1);
		return true;
	case SDLK_PAGEUP:
		move_selection(-page_rows);
		return true;
	case SDLK_PAGEDOWN:
		move_selection(page_rows);
		return true;
	case SDLK_HOME:
		if (!view_.empty()) {
			select(view_.front()->obj);
		}
		return true;
	case SDLK_END:
		if (!view_.empty()) {
			select(view_.back()->obj);
		}
		return true;
	case SDLK_LEFT:
	case SDLK_RIGHT:
		// The previous or next row of the tree.
		if (tree_) {
			if (node_.empty()) {
				tree_->state.set_selected("all");
			}
			tree_->on_key(chr == SDLK_RIGHT ? SDLK_DOWN : SDLK_UP, 0);
			if (!pending_node_.empty()) {
				const std::string id = std::move(pending_node_);
				pending_node_.clear();
				apply_node(id);
			}
		}
		return true;
	case SDLK_RETURN:
	case SDLK_KP_ENTER: {
		const Inv_row* row = row_of_selection();
		Action         which;
		if (row && main_action(*row, which)) {
			perform(which);
		}
		return true;
	}
	default:
		break;
	}
	return false;
}

bool Inventory_gump::handle_kbd_event(void* vev) {
	if (!vev) {
		return false;
	}
	SDL_Event&  ev      = *static_cast<SDL_Event*>(vev);
	SDL_Keycode unicode = 0;
	SDL_Keycode chr     = 0;
	Translate_keyboard(ev, chr, unicode, true);
	if (ev.type != SDL_EVENT_KEY_DOWN) {
		return false;
	}
	return key_down_event(chr, unicode);
}

/*
 *  Painting. The art pass has nothing to draw: the icons are scaled into the
 *  skin with everything else.
 */

void Inventory_gump::paint() {
	gwin->set_painted();
	if (skin_pass) {
		return;
	}
	// No theme could be loaded: a plain panel so the window is not invisible.
	Image_buffer8* ib = gwin->get_win()->get_ib8();
	const TileRect r  = get_rect();
	ib->fill8(0x10, r.w, r.h, r.x, r.y);
}

void Inventory_gump::paint_skin(Gump_skin& skin) {
	refresh();
	const Mui_theme& th    = skin.theme();
	Mui_painter&     p     = skin.painter();
	Image_buffer8*   buf   = p.get_buf();
	const TileRect   panel = get_rect();
	const TileRect   none(0, 0, 0, 0);
	if (!skin.base_valid(panel, none, none)) {
		skin.panel(panel, none);
		skin.store_base();
	}
	const float ks = float(skin.to_skin(panel).w) / total_w();    // Skin pixels per reference pixel.

	const uint8 c_text   = th.colour(Mui_colour::text);
	const uint8 c_dim    = th.colour(Mui_colour::text_dim);
	const uint8 c_panel  = th.colour(Mui_colour::panel);
	const uint8 c_alt    = th.colour(Mui_colour::panel_alt);
	const uint8 c_accent = th.colour(Mui_colour::accent);
	const uint8 c_on_acc = th.colour(Mui_colour::text_on_accent);
	const uint8 c_frame  = th.colour(Mui_colour::frame);
	const uint8 c_line   = th.colour(Mui_colour::frame_dark);
	const uint8 c_focus  = th.colour(Mui_colour::focus);
	const int   radius   = std::max(2, int(std::lround(4 * ks)));

	enum class Al {
		left,
		centre,
		right
	};
	auto font_at = [&](Mui_font_role role, float size) {
		return Mui_fonts::get().pick(th.font(role).face, std::max(1, int(std::lround(size * ks))));
	};
	// Text in a skin rectangle, vertically centred and elided to fit.
	auto text = [&](const TileRect& r, const std::string& s, Mui_font_role role, float size, uint8 fg, uint8 bg, Al al) {
		const Mui_text_font* f = font_at(role, size);
		if (!f || s.empty() || r.w <= 0) {
			return 0;
		}
		const std::string t  = f->width(s) <= r.w ? s : f->elide(s, r.w);
		const int         w  = f->width(t);
		const int         tx = al == Al::left ? r.x : al == Al::centre ? r.x + (r.w - w) / 2 : r.x + r.w - w;
		f->draw(buf, t, tx, r.y + (r.h - f->height()) / 2, fg, bg);
		return w;
	};
	auto sk = [&](const TileRect& game) {
		return skin.to_skin(game);
	};
	auto ref_sk = [&](const Ref& r) {
		return skin.to_skin(rect_of(r));
	};

	auto win_sk = [&](const Ref& r) {
		return skin.to_skin(window_rect_of(r));
	};
	// Title, over the sidebar.
	text(win_sk({14, 8, side_w_ - 20, 28}), msg(0xE7B, "Inventory"), Mui_font_role::heading, 15, th.colour(Mui_colour::title_text),
		 c_panel, Al::left);
	// Search box.
	{
		const TileRect r = sk(search_rect());
		p.rounded_fill(r, radius, c_alt);
		p.rounded_frame(r, radius, std::max(1, int(std::lround(ks))), search_focus_ ? c_focus : c_frame);
		TileRect inner = r;
		inner.x += int(std::lround(10 * ks));
		inner.w -= int(std::lround(14 * ks));
		if (search_.empty() && !search_focus_) {
			text(inner, msg(0xE52, "Search"), Mui_font_role::body, 12, c_dim, c_alt, Al::left);
		} else {
			const int w = text(inner, search_, Mui_font_role::body, 12, c_text, c_alt, Al::left);
			if (search_focus_) {
				const Mui_text_font* f = font_at(Mui_font_role::body, 12);
				const int            h = f ? f->height() : inner.h;
				p.fill_rect(
						TileRect(std::min(inner.x + w + 1, inner.x + inner.w - 1), r.y + (r.h - h) / 2, std::max(1, int(ks)), h),
						c_text);
			}
		}
	}
	// Group by and sort buttons.
	{
		const TileRect gr = group_rect();
		skin.plate(gr, group_open_);
		text(sk(gr), group_button_text(group_), Mui_font_role::body, 12, c_text, c_alt, Al::centre);
		const char*    key = sort_ == Inv_sort::name     ? "Name"
							 : sort_ == Inv_sort::weight ? "Weight"
							 : sort_ == Inv_sort::who    ? "Member"
														 : "Quantity";
		const unsigned id  = sort_ == Inv_sort::name     ? 0xE5A
							 : sort_ == Inv_sort::weight ? 0xE5B
							 : sort_ == Inv_sort::who    ? 0xE5C
														 : 0xE5D;
		const TileRect sr  = sort_rect();
		skin.plate(sr, false);
		text(sk(sr), msg(id, key) + (descending_ ? " ^" : " v"), Mui_font_role::body, 12, c_text, c_alt, Al::centre);
		skin.close_control(close_rect(), false, true);
	}
	// The sidebar: the tree, then a rule between it and the list.
	{
		const TileRect area = sk(side_rect());
		Mui_painter    tp(buf, th, ks);    // Reference pixels of the grid, so the tree sizes with the window.
		last_ks_ = ks;
		if (tree_) {
			int tw  = 0;
			int tht = 0;
			tree_->measure(tp, area.w, tw, tht);
			tree_scroll_ = std::clamp(tree_scroll_, 0, std::max(0, tht - area.h));
			tree_->rect  = TileRect(area.x, area.y - tree_scroll_, area.w, tht);
			last_tree_w_ = area.w;
			tp.push_clip(area);
			tree_->paint(tp);
			tp.pop_clip();
		}
		const TileRect rule = win_sk({side_w_ - 3, side_top, 1, ref_h - side_top - 8});
		p.fill_rect(TileRect(rule.x, rule.y, std::max(1, int(ks)), rule.h), c_line);
	}
	// Heading and columns.
	{
		text(ref_sk({12, 44, 536, 18}), node_label(), Mui_font_role::body, 11, c_dim, c_panel, Al::left);
		struct Col {
			float       x, w;
			unsigned    id;
			const char* en;
		};

		constexpr static Col cols[] = {
				{ col_item, 200, 0xE53,  "ITEM"},
				{  col_qty,  34, 0xE54,   "QTY"},
				{   col_wt,  34, 0xE55,    "WT"},
				{  col_who,  64, 0xE56,   "WHO"},
				{col_where, 104, 0xE57, "WHERE"}
        };
		for (const Col& c : cols) {
			std::string label = msg(c.id, c.en);
			std::transform(label.begin(), label.end(), label.begin(), [](unsigned char ch) {
				return char(std::toupper(ch));
			});
			text(ref_sk({c.x, 66, c.w, 14}), label, Mui_font_role::small, 10, c_dim, c_panel, Al::left);
		}
	}
	// Rows.
	const auto     vis     = visible_rows();
	const Inv_row* sel_row = row_of_selection();
	if (view_.empty()) {
		text(ref_sk({rows_x, rows_y + 16, rows_w, 24}), msg(0xE66, "Nothing here."), Mui_font_role::body, 12, c_dim, c_panel,
			 Al::centre);
	}
	for (const Vis_row& vr : vis) {
		const Inv_row& row = *vr.row;
		const TileRect r   = sk(vr.rect);
		const bool     on  = &row == sel_row;
		if (on) {
			p.rounded_fill(r, radius, c_alt);
			p.rounded_frame(r, radius, std::max(1, int(std::lround(ks))), c_accent);
		} else {
			p.hline(r.x + 2, r.y + r.h - 1, r.w - 4, c_line);
		}
		auto col = [&](float cx, float cw) {
			TileRect       c = r;
			const TileRect g = rect_of({cx, 0, cw, 1});
			c.x              = sk(g).x;
			c.w              = sk(g).w;
			return c;
		};
		const uint8 bg = on ? c_alt : c_panel;
		// The icon.
		TileRect icon = col(12, 20);
		icon.y += int(std::lround(2 * ks));
		icon.h -= int(std::lround(4 * ks));
		if (Shape_frame* frame = row.obj->get_shape()) {
			p.blit_shape(frame, icon, true);
		}
		const int indent = row.depth > 0 ? int(std::lround(8 * ks)) : 0;
		TileRect  name   = col(col_item, col_qty - col_item - 6);
		name.x += indent;
		name.w -= indent;
		text(name, row.name, Mui_font_role::body, 12, c_text, bg, Al::left);
		text(col(col_qty, 34), std::to_string(row.quantity), Mui_font_role::body, 12, c_text, bg, Al::left);
		text(col(col_wt, 34), weight_text(row.weight), Mui_font_role::body, 12, c_text, bg, Al::left);
		text(col(col_who, 64), member_name(row.member), Mui_font_role::body, 12, c_text, bg, Al::left);
		text(col(col_where, 104), where_text(row), Mui_font_role::body, 12, row.slot >= 0 ? c_accent : c_dim, bg, Al::left);
		// The action strip of the selected row.
		if (on && vr.strip.w > 0) {
			for (int a = 0; a < static_cast<int>(Action::count_); a++) {
				const Action   action = Action(a);
				const bool     usable = action_enabled(action, row);
				const TileRect br     = action_rect(action, vr.strip);
				const TileRect bs     = sk(br);
				const bool     open   = popup_ == action;
				const bool     main   = action == Action::ready && usable;
				if (main || open) {
					p.rounded_fill(bs, radius, c_accent);
				} else {
					skin.plate(br, false);
				}
				std::string label;
				switch (action) {
				case Action::ready:
					label = msg(0xE5E, "Ready on") + " v";
					break;
				case Action::give:
					label = msg(0xE5F, "Give") + " v";
					break;
				case Action::put_in:
					label = msg(0xE60, "Put in") + " v";
					break;
				case Action::use:
					label = msg(0xE61, "Use");
					break;
				case Action::drop:
					label = msg(0xE62, "Drop");
					break;
				default:
					label = msg(0xE63, "Show");
					break;
				}
				const uint8 fg  = (main || open) ? c_on_acc : (usable ? c_text : c_dim);
				const uint8 bgc = (main || open) ? c_accent : c_alt;
				text(bs, label, Mui_font_role::body, 11, fg, bgc, Al::centre);
			}
			// Stats, or the last refusal.
			TileRect stats = sk(rect_of({412, 0, 136, 1}));
			stats.y        = sk(vr.strip).y;
			stats.h        = sk(vr.strip).h;
			if (!status_.empty()) {
				text(sk(vr.strip), status_, Mui_font_role::body, 11, th.colour(Mui_colour::warning), c_panel, Al::right);
			} else {
				const Shape_info& inf = row.obj->get_info();
				std::string       line;
				if (const Weapon_info* wi = inf.get_weapon_info()) {
					line = msg(0xE67, "Dmg") + " " + std::to_string(wi->get_damage());
				} else if (inf.get_armor() > 0) {
					line = msg(0xE68, "Armour") + " " + std::to_string(inf.get_armor());
				}
				text(stats, line, Mui_font_role::body, 11, c_dim, c_panel, Al::left);
			}
		}
	}
	// A bar at the right edge when the list is longer than the window.
	if (int(view_.size()) > int(vis.size()) && !view_.empty()) {
		const TileRect track = ref_sk({548, rows_y, 4, rows_bottom - rows_y});
		p.rounded_fill(track, 1, c_alt);
		const float frac_top = float(top_) / float(view_.size());
		const float frac_len = std::min(1.0f, float(vis.size()) / float(view_.size()));
		TileRect    thumb    = track;
		thumb.y += int(float(track.h) * frac_top);
		thumb.h = std::max(int(4 * ks), int(float(track.h) * frac_len));
		p.rounded_fill(thumb, 1, c_accent);
	}
	// Party strip.
	{
		const TileRect line = ref_sk({8, 360, 544, 1});
		p.fill_rect(TileRect(line.x, line.y, line.w, std::max(1, int(ks))), c_line);
		const auto rects = portrait_rects();
		const int  n     = int(model_.members().size());
		for (int i = 0; i < n && i < int(rects.size()); i++) {
			const Inv_member& m  = model_.members()[size_t(i)];
			const TileRect    pr = sk(rects[size_t(i)]);
			const bool        on = m.npc == member_npc_;
			p.rounded_fill(pr, radius, c_alt);
			ShapeID face = portrait_of(m.actor);
			if (face.get_shapenum() >= 0) {
				if (Shape_frame* f = face.get_shape()) {
					p.blit_shape(f, pr, true);
				}
			}
			if (on) {
				p.rounded_frame(pr, radius, std::max(1, int(std::lround(2 * ks))), c_accent);
			}
			const float       full  = float(std::max(1, m.max_weight * 10));
			const float       frac  = std::clamp(float(m.weight) / full, 0.0f, 1.0f);
			const uint8       bar   = frac < 0.7f   ? th.colour(Mui_colour::success)
									  : frac < 0.9f ? th.colour(Mui_colour::warning)
													: th.colour(Mui_colour::danger);
			const std::string wtext = std::to_string(m.weight / 10) + "/" + std::to_string(m.max_weight);
			if (n <= 4) {
				const float cx = 8.0f + 136.0f * float(i) + 50;
				text(ref_sk({cx, party_y, 80, 16}), member_name(m.actor), Mui_font_role::body, 11, c_text, c_panel, Al::left);
				const TileRect tr = ref_sk({cx, party_y + 24, 70, 6});
				p.rounded_fill(tr, tr.h / 2, c_alt);
				p.rounded_fill(TileRect(tr.x, tr.y, std::max(tr.h, int(float(tr.w) * frac)), tr.h), tr.h / 2, bar);
				text(ref_sk({cx, party_y + 32, 80, 14}), wtext, Mui_font_role::small, 10, c_dim, c_panel, Al::left);
			} else {
				const float    slot = rows_w / float(n);
				const float    cx   = 8.0f + slot * float(i) + 4;
				const TileRect tr   = ref_sk({cx, party_y + 40, slot - 8, 5});
				p.rounded_fill(tr, tr.h / 2, c_alt);
				p.rounded_fill(TileRect(tr.x, tr.y, std::max(tr.h, int(float(tr.w) * frac)), tr.h), tr.h / 2, bar);
			}
		}
	}
	// The Group by list.
	if (group_open_) {
		TileRect lr = sk(group_entry_rect(0));
		lr.h        = sk(group_entry_rect(2)).y + sk(group_entry_rect(2)).h - lr.y;
		lr.enlarge(int(std::lround(2 * ks)));
		p.rounded_fill(lr, radius, c_alt);
		p.rounded_frame(lr, radius, std::max(1, int(std::lround(ks))), c_accent);
		for (int i = 0; i < 3; i++) {
			TileRect   er = sk(group_entry_rect(i));
			const bool on = Inv_group(i) == group_;
			if (on) {
				p.rounded_fill(er, radius, c_accent);
			}
			er.x += int(std::lround(8 * ks));
			er.w -= int(std::lround(12 * ks));
			text(er, group_label(Inv_group(i)), Mui_font_role::body, 12, on ? c_on_acc : c_text, on ? c_accent : c_alt, Al::left);
		}
	}
	// The popup list over the rows.
	if (popup_open()) {
		const TileRect pr = sk(popup_rect());
		p.rounded_fill(pr, radius, c_alt);
		p.rounded_frame(pr, radius, std::max(1, int(std::lround(ks))), c_accent);
		for (int i = popup_top_; i < popup_top_ + popup_visible() && i < int(popup_entries_.size()); i++) {
			TileRect er = sk(popup_entry_rect(i));
			er.x += int(std::lround(4 * ks));
			er.w -= int(std::lround(8 * ks));
			text(er, popup_entries_[size_t(i)].label, Mui_font_role::body, 12, c_text, c_alt, Al::left);
		}
	}
}
