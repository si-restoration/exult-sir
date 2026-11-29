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

#ifndef INVENTORY_GUMP_H
#define INVENTORY_GUMP_H

#include "Gump.h"
#include "Gump_widget.h"
#include "Inv_categories.h"
#include "Inv_model.h"
#include "Mui_theme.h"
#include "objs.h"

#include <array>
#include <memory>
#include <string>
#include <utility>
#include <vector>

class Actor;
class Mui_tree;
class Container_game_object;
class Game_object;
class Inventory_gump;

/*
 *  Receives the presses of the screen's own controls (tabs, buttons, the
 *  search box ...). Dragging_info hands a click that no object or button
 *  took to Gump::forward_mouse_down, and routes the release back here, so
 *  every other spot of the panel still drags the window.
 */
class Inv_hit_widget : public Gump_widget {
public:
	explicit Inv_hit_widget(Inventory_gump* owner);
	bool mouse_down(int mx, int my, MouseButton button) override;
	bool mouse_up(int mx, int my, MouseButton button) override;
	bool mouse_drag(int mx, int my) override;

	void paint() override {}

private:
	Inventory_gump* gump;
	int             kind = 0;
	int             arg  = 0;
};

/*
 *  The party inventory screen: every item the party carries in one compact
 *  window (docs/modern_ui.md, "Party Inventory"). It is not a Mui_window: the
 *  game keeps running behind it (unless gumps_dont_pause_game says it
 *  must stop), the title bar and any spot without a control drag it, and a
 *  row is a real object, so Dragging_info moves it to a portrait, a bag, a
 *  container or paperdoll gump or the ground through the usual paths.
 *
 *  Drawn through Gump_skin with the menu theme, or the Modern theme when the
 *  menu style is classic. The layout is made on a grid in reference pixels
 *  and scaled by the menu size, like the themed menus: a sidebar with the
 *  +/- tree (Mui_tree) as wide as its longest label, then the 560 x 420
 *  list part. "Group by" (Companion, Item, Container) at the top right
 *  rebuilds the tree; selecting a node shows its items.
 */
class Inventory_gump : public Gump {
public:
	// What a control does; the numbers are what Inv_hit_widget passes around.
	enum class Kind : int {
		none = 0,
		close,
		search,
		member,
		sort,
		tab,        // arg: Inv_tab
		action,     // arg: Action
		popup,      // arg: index of the entry
		portrait,      // arg: index in the party strip
		tree,          // A row of the sidebar tree (the point is queued with it).
		group,         // The Group by button.
		group_entry,    // arg: Inv_group
		sort_entry      // arg: index in the Sort list
	};

	enum class Action : int {
		ready = 0,
		give,
		put_in,
		use,
		drop,
		show,
		count_
	};

	struct Hit {
		Kind kind = Kind::none;
		int  arg  = 0;

		bool operator==(const Hit& o) const {
			return kind == o.kind && arg == o.arg;
		}
	};

	// What a popup list offers.
	struct Popup_entry {
		std::string            label;
		Actor*                 member = nullptr;
		Container_game_object* bag    = nullptr;
	};

	Inventory_gump(int initx, int inity);
	~Inventory_gump() override;

	// The model rows and view (for the Gump_manager helpers and tests).
	const std::vector<const Inv_row*>& view() const {
		return view_;
	}

	// Show only this bag and the bags in it (nullptr: everything).
	void set_bag_filter(Container_game_object* bag);

	// The bag the screen is filtered to, or nullptr (compare only).
	Game_object* get_bag_filter() const {
		return bag_filter_.lock().get();
	}

	void         set_tab(Inv_tab tab);
	void         set_member(int npc);    // -1: the whole party.
	void         set_sort(Inv_sort sort, bool descending);
	void         set_search(const std::string& text);
	void         select(Game_object* obj);
	Game_object* selected() const;

	Inv_tab get_tab() const {
		return tab_;
	}

	const std::string& get_subgroup() const {
		return subgroup_;
	}

	bool get_nearby() const {
		return nearby_only_;
	}

	// Tiles around a member where containers on the ground are listed (0: none).
	void set_nearby_radius(int tiles) {
		model_.set_nearby_radius(tiles);
		refresh();
	}

	// Whether the selected row allows the action (for the tests).
	bool selected_allows(Action action) const {
		const Inv_row* row = row_of_selection();
		return row && action_enabled(action, *row);
	}

	void refresh_now() {
		refresh();
	}

	const Inv_model& get_model() const {
		return model_;
	}

	int get_member() const {
		return member_npc_;
	}

	Inv_sort get_sort() const {
		return sort_;
	}

	bool is_descending() const {
		return descending_;
	}

	// Display pixels per reference pixel at the last paint.
	float ui_scale() const {
		return last_ks_;
	}

	const std::string& get_search() const {
		return search_;
	}

	int tab_count(Inv_tab tab) const;

	// The sidebar tree: how it groups, the selected node (Inv_model::node_filter ids).
	void set_group(Inv_group group);

	Inv_group get_group() const {
		return group_;
	}

	bool select_node(const std::string& id);

	const std::string& get_node() const {
		return node_;
	}

	const Mui_tree* get_tree() const {
		return tree_.get();
	}

	const Inv_model& model() const {
		return model_;
	}

	// Centre of a tree row (or its +/- box) in game coordinates; false if not shown.
	bool tree_centre(const std::string& id, bool box, int& gx, int& gy) const;
	// Do the tree labels, the Group by label and the heading fit unshortened?
	// False with the first that does not in `why`.
	bool labels_fit(std::string& why) const;
	// Run an action on the selected row now. `to` (an index of the popup
	// list the action would show, -1: none) and `quantity` (-1: ask for a
	// number when a stack is split) are for the keyboard and the tests.
	Inv_result perform(Action action, int to = -1, int quantity = -1);
	// The first popup entry list the action would offer for the selection.
	std::vector<Popup_entry> targets_for(Action action) const;

	bool popup_open() const {
		return popup_ != Action::count_;
	}

	// Centre of a control in game coordinates, for the tests (false: not shown).
	bool hit_centre(Hit hit, int& gx, int& gy) const;
	bool row_centre(const Game_object* obj, int& gx, int& gy) const;
	// The screen of a party member's portrait.
	bool portrait_centre(const Actor* member, int& gx, int& gy) const;

	std::string status_text() const {
		return status_;
	}

	// Is the whole window on the display?
	bool on_display() const;

	// Game coordinates per reference pixel (the theme's ui scale over the gump layer's).
	float game_scale() const;
	// The standard frame as last painted (title bar, X, search box, the Group by filter).
	bool frame_metrics(Mui_frame_rects& out) const override;

	// Is the Group by or Sort list open?
	bool group_list_open() const {
		return group_open_ || sort_open_;
	}

	// The keyboard focus: which control Tab has reached (for the tests).
	enum class Focus : int {
		list = 0,
		search,
		group,
		sort,
		tree,
		close,
		count_
	};

	Focus get_focus() const {
		return focus_;
	}

	static const char* focus_name(Focus f);

	// A key as the screen gets it from the keyboard (tests: no modifiers).
	bool key_for_test(SDL_Keycode key) {
		return key_down_event(key, 0);
	}

	// Every focusable control's rectangle in display pixels (for the hit-size tests).
	std::vector<std::pair<std::string, TileRect>> focus_rects() const;

	// Gump overrides.
	TileRect               get_rect() const override;
	bool                   has_point(int sx, int sy) const override;
	TileRect               get_dirty() override;
	Game_object*           get_owner() override;
	Container_game_object* find_actor(int mx, int my) override;
	TileRect               get_shape_rect(const Game_object* obj) const override;
	void                   get_shape_location(const Game_object* obj, int& ox, int& oy) const override;
	Game_object*           find_object(int mx, int my) override;
	void                   object_pressed(Game_object* obj) override;
	bool add(Game_object* obj, int mx = -1, int my = -1, int sx = -1, int sy = -1, bool dont_check = false, bool combine = false)
			override;
	void         remove(Game_object* obj) override;
	Gump_widget* forward_mouse_down(int mx, int my, MouseButton button) override;
	bool         mousewheel_up(int mx, int my) override;
	bool         mousewheel_down(int mx, int my) override;
	bool         handle_kbd_event(void* ev) override;

	// Gamepad: the d-pad and A act as the keys; LB/RB move between the
	// controls; X picks an item up and puts it down (Left/Right choose a
	// party member, Up/Down a row); Y steps through the row's actions.
	bool pad_navigable() const override {
		return true;
	}

	bool pad_action(Pad_logic::Win_action a) override;
	// For the tests: what the pad holds ("" if nothing) and the action Y chose.
	std::string pad_held_name() const;

	int pad_held_to() const {
		return held_to_;
	}

	std::string  pad_pick_name() const;
	void         update_gump() override;
	void         paint() override;

	bool themable() const override {
		return true;
	}

	void paint_skin(Gump_skin& skin) override;

	// For Inv_hit_widget.
	Hit  hit_at(int mx, int my) const;
	void queue(Hit hit);
	void queue_tree_click(int mx, int my);

	// The last place and tab the window was left at (kept for the session).
	static bool remembered_position(int& x, int& y);

private:
	// The layout, in skin (display) pixels, from the standard frame.
	struct Lay {
		Mui_frame_rects fr;
		float           s     = 1;    // Display pixels per reference pixel.
		int             gap   = 0;
		int             ch    = 0;    // Control height.
		int             lab_h = 0;    // A small label line.
		TileRect        group_label{0, 0, 0, 0};
		TileRect        group{0, 0, 0, 0};
		TileRect        sort_label{0, 0, 0, 0};
		TileRect        sort{0, 0, 0, 0};
		TileRect        side{0, 0, 0, 0};    // The tree.
		TileRect        list{0, 0, 0, 0};    // Heading, columns and rows.
		TileRect        heading{0, 0, 0, 0};
		TileRect        cols{0, 0, 0, 0};
		TileRect        rows{0, 0, 0, 0};
		TileRect        party{0, 0, 0, 0};
		TileRect        page{0, 0, 0, 0};    // The body page.
		int             row_h     = 0;
		int             strip_h   = 0;
		int             col_icon  = 0;
		int             col_item  = 0;
		int             col_qty   = 0;
		int             col_wt    = 0;
		int             col_who   = 0;
		int             col_where = 0;
		int             w_qty     = 0;
		int             w_wt      = 0;
		int             w_who     = 0;
		int             w_where   = 0;
	};

	struct Vis_row {
		const Inv_row* row;
		TileRect       rect;     // The row, skin pixels.
		TileRect       strip;    // The action strip under it (w == 0: none).
		int            index;    // In view_.
	};

	Inv_model                                  model_;
	std::vector<const Inv_row*>                view_;
	std::array<int, Inv_categories::tab_count> counts_{};
	Inv_tab                                    tab_        = Inv_tab::all;
	bool                                       carried_only_ = false;
	std::string                                subgroup_;                // With tab_: only this subgroup of it.
	bool                                       nearby_only_  = false;    // Showing the containers on the ground near the party.
	Inv_group                                  group_        = Inv_group::companion;
	std::unique_ptr<Mui_tree>                  tree_;
	std::string                                tree_sig_;    // What the tree was built from.
	std::string                                node_ = "all";
	std::string                                pending_node_;
	std::vector<std::pair<int, int>>           tree_clicks_;
	float                                      side_w_      = 190;    // Sidebar width, reference pixels.
	int                                        tree_scroll_ = 0;      // Skin pixels.
	bool                                       group_open_  = false;
	bool                                       sort_open_   = false;
	Focus                                      focus_       = Focus::list;
	int                                        list_sel_    = 0;    // Keyboard choice in the Group by or Sort list.
	int                                        popup_sel_   = 0;    // Keyboard choice in an action's list.
	float                                      last_ks_     = 0;    // Skin pixels per reference pixel at the last paint.
	int                                        last_tree_w_ = 0;
	int                                        member_npc_ = -1;
	Inv_sort                                   sort_       = Inv_sort::name;
	bool                                       descending_ = false;
	std::string                                search_;
	bool                                       search_focus_ = false;
	Game_object_weak                           selected_;
	Game_object_weak                           bag_filter_;
	int                                        top_   = 0;    // First visible row of view_.
	Action                                     popup_ = Action::count_;
	Game_object_shared                         held_;             // Picked up with the pad's X.
	int                                        held_to_  = -1;    // Put down on this party member; -1: the selected row.
	Action                                     pad_pick_ = Action::count_;    // The action Y chose, waiting for A.
	std::vector<Popup_entry>                   popup_entries_;
	int                                        popup_top_ = 0;
	std::string                                status_;
	unsigned                                   status_until_ = 0;
	bool                                       want_close_   = false;
	std::vector<Hit>                           pending_;
	Inv_hit_widget*                            hit_widget_ = nullptr;
	// The member whose item was found last (for Dragging_info's range check)
	// and where a dragged item came from (for put_back).
	Actor*           owner_member_ = nullptr;
	Game_object_weak origin_parent_;
	int              origin_slot_ = -1;

	void refresh();
	void keep_on_screen();
	bool display_offset(int& dx, int& dy) const;
	// The layout now; false before the first paint (no skin yet). All
	// rectangles of the layout are skin (display) pixels.
	bool lay(Lay& out) const;
	// A game point in skin pixels, and a skin rectangle in game coordinates.
	bool     to_skin_pt(int mx, int my, int& sx, int& sy) const;
	TileRect to_game(const TileRect& r) const;
	// The window's size in display pixels (the main window size of the UI Standard).
	void        display_size(int& w, int& h) const;
	TileRect    side_rect() const;
	TileRect    group_rect() const;
	TileRect    group_entry_rect(int index) const;
	TileRect    sort_entry_rect(int index) const;
	int         rows_fit() const;
	void        move_focus(int dir);
	void        activate_focus();
	bool        to_tree(int mx, int my, int& tx, int& ty) const;
	void        rebuild_tree();
	void        apply_node(const std::string& id);
	void        sync_tree(const std::string& id);
	std::string node_label() const;
	// Layout, reference grid.
	std::vector<Vis_row>                      visible_rows() const;
	TileRect                                  action_rect(Action action, const TileRect& strip) const;
	TileRect                                  popup_rect() const;
	TileRect                                  popup_entry_rect(int index) const;
	int                                       popup_visible() const;
	std::vector<TileRect>                     portrait_rects() const;
	int                                       member_at(int mx, int my) const;
	TileRect                                  close_rect() const;
	TileRect                                  search_rect() const;
	TileRect                                  sort_rect() const;
	TileRect                                  rows_rect() const;
	bool                                      action_enabled(Action action, const Inv_row& row) const;
	bool                                      main_action(const Inv_row& row, Action& which) const;
	int                                       selected_index() const;
	void                                      ensure_visible();
	void                                      move_selection(int delta);
	void                                      apply(Hit hit);
	void                                      open_popup(Action action);
	void                                      close_popup();
	void                                      set_status(const std::string& text);
	void                                      remember_position() const;
	Inv_result                                run_action(Action action, const Popup_entry* entry, int quantity);
	bool                                      key_down_event(SDL_Keycode chr, SDL_Keycode unicode);
	void                                      pad_hold_status();
	void                                      pad_put_down();
	const Inv_row*                            row_of_selection() const;
	const Inv_row*                            row_at(int mx, int my, int* index = nullptr) const;

	friend class Inv_hit_widget;
};

#endif
