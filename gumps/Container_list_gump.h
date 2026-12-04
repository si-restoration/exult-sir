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

#ifndef CONTAINER_LIST_GUMP_H
#define CONTAINER_LIST_GUMP_H

#include "Gump.h"
#include "Mui_theme.h"
#include "gumpinf.h"

#include <memory>
#include <string>
#include <vector>

class Dynamic_list_widget;
class Dynamic_shape_widget;
class Mui_tree;
struct Mui_tree_node;
class Container_tree_hit;

// Gump_skin::Art_band without the header: top, bottom, keep_l, keep_r.
struct Gump_skin_band {
	int top    = -1;
	int bottom = -1;
	int keep_l = 0;
	int keep_r = 0;
};

/*
 *  The list view of a container: a background (by default the scroll
 *  gump, widened at run time) with a Dynamic_list_widget of the items on
 *  the left and the selected item enlarged on the right (a bound
 *  Dynamic_shape_widget), and the container's own picture hanging off
 *  the background's bottom-left.  One gump draws both, so they move,
 *  raise and close as one.  Where everything goes comes from the
 *  list_layout section of gump_info.txt (List_layout).
 *
 *  The gump keeps the container's own gump shape as its ShapeID, so
 *  Gump_manager and usecode still find it by that shape, and paints the
 *  background from a separate ShapeID.  x, y are the background's
 *  top-left; the picture's hotspot is at (x + pic_x, y + pic_y).
 *  object_area and the checkmark are the container's own, shifted by
 *  that offset, so the base class code places, paints, hit-tests and
 *  drops the picture's objects as the picture view does.  Objects'
 *  tx/ty are the state both views share.
 */
class Container_list_gump : public Gump {
public:
	Container_list_gump(Container_game_object* cont, int initx, int inity, int shnum);
	~Container_list_gump() override;

	// Can the list view show a container with this gump shape?  Not if
	// its layout is off, or the background is not the frame the layout
	// was made for.
	static bool is_available(int shnum);

	Gump* clone(Container_game_object* cont, int initx, int inity) override;

	TileRect get_rect() const override;
	bool     has_point(int sx, int sy) const override;
	TileRect get_dirty() override;

	TileRect     get_shape_rect(const Game_object* obj) const override;
	void         get_shape_location(const Game_object* obj, int& ox, int& oy) const override;
	Game_object* find_object(int mx, int my) override;
	void         object_pressed(Game_object* obj) override;
	bool add(Game_object* obj, int mx = -1, int my = -1, int sx = -1, int sy = -1, bool dont_check = false, bool combine = false)
			override;
	void remove(Game_object* obj) override;

	void paint() override;
	void update_gump() override;

	// Drawn with the menu theme? See Gump_theme::wants().
	bool themable() const override;
	// Themed: the panel, title, divider, item details, rows and arrows.
	void paint_skin(Gump_skin& skin) override;
	// The themed view closes by its X in the panel's corner (the picture's
	// checkmark is not drawn or clicked there).
	Gump_button* on_button(int mx, int my) override;

	const TileRect& get_close_rect() const {
		return close_rect;
	}

	// The standard frame of the themed view as last painted.
	bool frame_metrics(Mui_frame_rects& out) const override;
	bool close_centre(int& gx, int& gy) const override;
	// Gamepad (themed only; Classic stays as part 1): a pointer between the
	// items and buttons (Gump::pad_pointer_action).
	bool pad_navigable() const override;

	bool pad_action(Pad_logic::Win_action a) override {
		return pad_pointer_action(a);
	}

	// The title bar's text: the container's name, after its owner's when a
	// party member carries it ("Iolo: Backpack").
	std::string title_text() const;
	// Themed: the picture's centre and the list window's, display pixels (for the tests).
	bool picture_centres(int& picture_cx, int& window_cx) const;
	// Themed: the picture's vertical centre and the window's, game pixels (for the tests).
	bool picture_centres_y(int& picture_cy, int& window_cy) const;

	// Themed: is the picture on the left of the window, and its body's and the window's game rectangles (tests).
	bool picture_side_left() const {
		return pic_left;
	}

	bool picture_rects(TileRect& body, TileRect& window) const;
	// The tree (themed): node of a container ("" if none), the node ids showing, and the shown node's.
	std::string tree_node_of(const Game_object* cont) const;
	int         tree_node_count() const;
	bool        tree_is_open(const std::string& id) const;
	std::string tree_selected() const;
	// Centre of a node's row or its +/- box, game pixels (false when scrolled out or not themed).
	bool tree_centre(const std::string& id, bool box, int& gx, int& gy) const;
	// Select a node as a click on it would.
	void tree_select(const std::string& id);

	// Is the tree's own keyboard focus on (Tab moves it between the tree and the list)?
	bool tree_focused() const {
		return tree_focus;
	}

	// The rectangles of the themed columns, game pixels relative to the window (tests).
	bool column_rects(TileRect& tree, TileRect& list, TileRect& detail, int& row_h) const;
	void queue_tree_click(int mx, int my);
	// Tests: do the columns follow the column rule and the rows the control height (within a game pixel)? why says how not.
	bool proportions_ok(std::string& why) const;
	// Tests: the painted frame is the window, and the title bar, close box, tree, list and detail panel lie inside it
	// while the picture does not touch it (game pixels). why names what is out.
	bool layout_inside(std::string& why) const;
	// Tests: the pixels of the checkmark's strip colours left in a container gump picture after its strip is cleared
	// (-1: no such picture); has_strip tells whether it has one.
	static int strip_leftover(int gump_shape, bool& has_strip);
	// Tests: items in the list, a "N-M of T" line showing, the old arrows still reachable, the rows' scroll controls.
	int          list_count() const;
	bool         paging_text_shown() const;
	bool         arrows_reachable();
	bool         list_scrolls() const;
	bool         key_down(SDL_Keycode chr, SDL_Keycode unicode) override;
	Gump_widget* forward_mouse_down(int mx, int my, MouseButton button) override;

	bool mousewheel_up(int mx, int my) override;
	bool mousewheel_down(int mx, int my) override;

	// Step through the containers inside the one the gump was opened for.
	void prev_container();
	void next_container();

	// Usecode to run when the view opens (-1 = none).
	int get_open_fn() const {
		return layout.open_fn;
	}

	// A plain bag, backpack or chest: not an actor, spellbook, locked or
	// usecode-driven container.
	static bool can_step_into(Game_object* obj);

private:
	List_layout          layout;            // Chosen when the view opens.
	ShapeID              background;        // The background art.
	Dynamic_list_widget* list = nullptr;    // The rows (in elems).
	// The container's picture: its hotspot, rel. to x, y.
	int                              pic_x = 0;
	int                              pic_y = 0;
	Checkmark_button*                check = nullptr;           // On the picture.
	TileRect                         close_rect{0, 0, 0, 0};    // The themed X (screen), empty when not themed.
	bool                             themed   = false;          // Laid out for the skin (picture centred, title bar).
	int                              check_dx = 0;              // The checkmark's place on the picture, from its hotspot.
	int                              check_dy = 0;
	std::unique_ptr<Mui_frame_rects> last_frame;    // The frame last painted (themed).
	// Object last found in the picture by find_object(), or null.
	Game_object* picture_hit = nullptr;
	// The container the gump was opened for; the arrows step through the
	// containers inside it.
	std::weak_ptr<Game_object> root;
	// The themed window's size in game pixels (main window size, whole game pixels).
	int  win_w      = 0;
	int  win_h      = 0;
	bool pic_left   = true;    // Themed: the picture is on the left of the window.
	int  pic_body_l = 0;       // Themed: the picture's columns without its strip, from the frame's left.
	int  pic_body_r = 0;
	// The nesting tree (themed) and where the columns are, relative to the window.
	std::unique_ptr<Mui_tree>                                       tree;
	std::string                                                     tree_sig;
	std::string                                                     tree_shown;    // Node of the container the tree last revealed.
	std::string                                                     tree_state;
	bool                                                            tree_seen = false;
	std::vector<std::pair<std::string, std::weak_ptr<Game_object>>> tree_conts;
	std::vector<std::pair<int, int>>                                tree_clicks;
	std::string                                                     pending_node;
	bool                                                            tree_focus  = false;
	int                                                             tree_scroll = 0;    // Skin pixels.
	TileRect                                                        col_tree{0, 0, 0, 0};
	TileRect                                                        col_list{0, 0, 0, 0};
	TileRect                                                        col_detail{0, 0, 0, 0};
	int                                                             col_row_h  = 0;
	int                                                             skin_k     = 1;    // Skin pixels per game pixel (last paint).
	Container_tree_hit*                                             hit_widget = nullptr;
	Dynamic_shape_widget*                                           preview    = nullptr;
	Gump_widget*                                                    nav_prev   = nullptr;
	Gump_widget*                                                    nav_next   = nullptr;
	void                                                            window_size(int& gw, int& gh) const;
	void                                                            sync_tree();
	void tree_node_fill(Container_game_object* cont, Mui_tree_node& node, std::string& sig, int depth);

	static int  background_shape(const List_layout& L);
	static void collect_nested(Container_game_object* cont, std::vector<Container_game_object*>& out);
	void        step(int delta);
	void        show_container(Container_game_object* cont);
	void        set_picture();
	// The strip the picture's checkmark sits on (Gump_skin::find_band).
	Gump_skin_band picture_band() const;
	bool           on_picture(int sx, int sy) const;
	TileRect       picture_body_rect() const;
	void           paint_background();
	void           paint_title();
	void           paint_panel();
	void           paint_art();
};

#endif
