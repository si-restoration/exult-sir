/*
Copyright (C) 2000-2024 The Exult Team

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

#ifndef GUMP_H
#define GUMP_H

#include "exceptions.h"
#include "ignore_unused_variable_warning.h"
#include "rect.h"
#include "shapeid.h"

#ifdef __GNUC__
#	pragma GCC diagnostic push
#	pragma GCC diagnostic ignored "-Wold-style-cast"
#	pragma GCC diagnostic ignored "-Wzero-as-null-pointer-constant"
#	if !defined(__llvm__) && !defined(__clang__)
#		pragma GCC diagnostic ignored "-Wuseless-cast"
#	endif
#endif    // __GNUC__
#include <SDL3/SDL_events.h>
#include <SDL3/SDL_keycode.h>
#ifdef __GNUC__
#	pragma GCC diagnostic pop
#endif    // __GNUC__

#include <cmath>
#include <cstdlib>
#include <memory>
#include <vector>

// Wheel input. A mouse wheel turns in whole notches; a Mac trackpad two-finger swipe arrives as many small
// fractional events (SDL 3 "precise" scrolling, x and y both, then a momentum tail). classify_wheel tells them apart
// by the fractional amounts, and treats whole-number events within 300 ms of a fractional one as the same swipe.
struct Wheel_step {
	bool  precise;    // A trackpad swipe: pan, do not step.
	float dx, dy;     // Notches; dy > 0 scrolls up, dx > 0 scrolls right.
};

inline Wheel_step classify_wheel(const SDL_MouseWheelEvent& w) {
	static Uint64 last_precise_ns = 0;
	const bool    fractional      = w.x != std::trunc(w.x) || w.y != std::trunc(w.y);
	if (fractional) {
		last_precise_ns = w.timestamp != 0 ? w.timestamp : 1;
	}
	const bool recent = last_precise_ns != 0 && w.timestamp >= last_precise_ns && w.timestamp - last_precise_ns < 300000000ULL;
	return {fractional || recent, w.x, w.y};
}

// A laptop trackpad reports its touches as an indirect touch device. Its two-finger swipe also arrives as a precise
// wheel event, so the touchscreen two-finger scroll code (finger motion) must leave it alone or it scrolls twice.
inline bool is_indirect_touch(SDL_TouchID id) {
	const SDL_TouchDeviceType t = SDL_GetTouchDeviceType(id);
	return t == SDL_TOUCH_DEVICE_INDIRECT_ABSOLUTE || t == SDL_TOUCH_DEVICE_INDIRECT_RELATIVE;
}

// Adds up small amounts and hands back whole notches (0 until a notch is reached; a change of direction restarts).
struct Wheel_accum {
	float acc = 0;

	int take(float d) {
		if (d * acc < 0) {
			acc = 0;
		}
		acc += d;
		const int n = int(acc);
		acc -= float(n);
		return n;
	}
};

namespace Pad_logic {
	enum class Win_action : unsigned char;
	enum class Dir : unsigned char;
}    // namespace Pad_logic
class Checkmark_button;
class Container_game_object;
class Game_object;
class Game_window;
class Gump_button;
class Gump_manager;
class Gump_skin;
struct Mui_frame_rects;
class Gump_widget;

// Base Class shared by Gumps and Widgetss
class Gump_Base : public ShapeID, public Paintable {
public:
	Gump_Base(int shnum, int frnum, ShapeFile shfile) : ShapeID(shnum, frnum, shfile) {}

	virtual int  get_x() const               = 0;
	virtual int  get_y() const               = 0;
	virtual void set_pos(int newx, int newy) = 0;

	enum class MouseButton {
		Unknown = 0,
		Left    = 1,
		Middle  = 2,
		Right   = 3,
	};
	//! Get button at point in screenspace
	virtual Gump_button* on_button(int mx, int my) = 0;

	//! Transform point from screen space to local
	virtual void screen_to_local(int& sx, int& sy) const = 0;

	//! Transform point deom local to screen space
	virtual void local_to_screen(int& sx, int& sy) const = 0;

	// Basic Input events These all return true if the event was handled
	// coords are all in screen space

	virtual bool mouse_down(int mx, int my, MouseButton button) {
		ignore_unused_variable_warning(mx, my, button);
		return false;
	}

	virtual bool mouse_up(int mx, int my, MouseButton button) {
		ignore_unused_variable_warning(mx, my, button);
		return false;
	}

	virtual bool mousewheel_down(int mx, int my) {
		ignore_unused_variable_warning(mx, my);
		return false;
	}

	virtual bool mousewheel_up(int mx, int my) {
		ignore_unused_variable_warning(mx, my);
		return false;
	}

	// A trackpad two-finger swipe (an SDL wheel event with fractional amounts, see classify_wheel). dx, dy are in
	// wheel notches: dy > 0 scrolls up, dx > 0 scrolls right. The default turns whole notches into
	// mousewheel_up/down, so every list and page scrolls at the rate of a mouse wheel.
	virtual bool precise_scroll(int mx, int my, float dx, float dy) {
		ignore_unused_variable_warning(dx);
		const int n    = wheel_acc.take(dy);
		bool      used = false;
		for (int i = 0; i < std::abs(n) && i < 8; ++i) {
			used = (n > 0 ? mousewheel_up(mx, my) : mousewheel_down(mx, my)) || used;
		}
		return used;
	}

	// A trackpad pinch (SDL 3.4+). scale is the change since the last call (> 1 zooms in); 0 means the gesture
	// began or ended. Position is the pointer: SDL's pinch event carries no centre.
	virtual bool pinch(int mx, int my, float scale) {
		ignore_unused_variable_warning(mx, my, scale);
		return false;
	}

	virtual bool mouse_drag(int mx, int my) {
		ignore_unused_variable_warning(mx, my);
		return false;
	}

	// The key event as SDL delivered it, just before key_down gets the
	// translated key (the keypad is mapped by NumLock there).
	virtual void raw_key_event(const SDL_Event& ev) {
		ignore_unused_variable_warning(ev);
	}
	virtual bool key_down(SDL_Keycode chr,
						  SDL_Keycode unicode) {    // Key pressed
		ignore_unused_variable_warning(chr, unicode);
		return false;
	}

	virtual bool text_input(const char* text) {    // complete string input
		ignore_unused_variable_warning(text);
		return false;
	}

	virtual bool is_draggable() const = 0;

	virtual Container_game_object* get_container() {
		return nullptr;
	}

	virtual void close() {}

	virtual bool run() {
		return false;
	}

	virtual int get_debug_flags() const {
		return 0;
	}

private:
	Wheel_accum wheel_acc;
};

/*
 *  A gump contains an image of an open container from "gumps.vga".
 */
class Gump : nonreplicatable, public Gump_Base {
protected:
	Gump() = delete;
	Container_game_object* container;        // What this gump shows.
	int                    x, y;             // Location on screen.
	TileRect               object_area{};    // Area to paint objects in, rel. to
	using Gump_elems = std::vector<Gump_widget*>;
	Gump_elems elems;          // Includes 'checkmark'.
	bool       handles_kbd;    // Kbd can be handled by gump.
	void       set_object_area(TileRect area, int checkx, int checky, bool set_check = true);

	void set_object_area(const TileRect& area) {
		set_object_area(area, 0, 0, false);
	}

	void add_elem(Gump_widget* w) {
		if (w) {
			elems.push_back(w);
		}
	}

	void center_rect_on_screen(const TileRect& rect);
	// Paint the objects in object_area, placing unplaced ones.
	void paint_objects();
	// Put obj's hotspot at a screen point, kept inside object_area.
	void place_object(Game_object* obj, int sx, int sy);
	// Apply gump_info.txt's container area and checkmark, if any.
	// check_tab, if given, receives the checkmark's tab flag.
	static void read_gump_info(int shnum, TileRect& area, int& checkx, int& checky, bool* check_tab = nullptr);

public:
	const Gump_elems& get_elems() const {
		return elems;
	}

	Gump_elems& get_elems() {
		return elems;
	}

	friend class Gump_model;
	Gump(Container_game_object* cont, int initx, int inity, int shnum, ShapeFile shfile = SF_GUMPS_VGA);
	// Create centered.
	Gump(Container_game_object* cont, int shnum, ShapeFile shfile = SF_GUMPS_VGA);
	// Clone.
	Gump(Container_game_object* cont, int initx, int inity, Gump* from);
	~Gump() override;

	virtual Gump* clone(Container_game_object* obj, int initx, int inity) {
		ignore_unused_variable_warning(obj, initx, inity);
		return nullptr;
	}

	int get_x() const override {    // Get coords.
		return x;
	}

	int get_y() const override {
		return y;
	}

	void set_pos(int newx, int newy) override;

	void set_pos();    // Set centered.

	Container_game_object* get_container() override {
		return container;
	}

	virtual Container_game_object* find_actor(int mx, int my) {
		ignore_unused_variable_warning(mx, my);
		return nullptr;
	}

	bool can_handle_kbd() const {
		return handles_kbd;
	}

	inline Container_game_object* get_cont_or_actor(int mx, int my) {
		Container_game_object* ret = find_actor(mx, my);
		if (ret) {
			return ret;
		}
		return get_container();
	}

	// Subclasses that don't draw objects at their stored tx/ty (the list
	// view) report where they actually draw them.
	// Get screen rect. of obj. in here.
	virtual TileRect get_shape_rect(const Game_object* obj) const;
	// Get screen loc. of object.
	virtual void get_shape_location(const Game_object* obj, int& ox, int& oy) const;
	// Find obj. containing mouse point.
	virtual Game_object* find_object(int mx, int my);

	// Mouse pressed on one of this gump's objects (before any drag).
	// List-style gumps select a row here.
	virtual void object_pressed(Game_object* obj) {
		ignore_unused_variable_warning(obj);
	}

	virtual TileRect     get_dirty();    // Get dirty rect. for gump+contents.
	virtual Game_object* get_owner();    // Get object this belongs to.
	// Is a given point on a button?
	Gump_button* on_button(int mx, int my) override;
	// Forward mouse event to child widgets (e.g. slider thumb/track).
	virtual Gump_widget* forward_mouse_down(int mx, int my, MouseButton button);

	// Get custom click name for status bar display (nullptr = use default).
	virtual const char* get_click_name() const {
		return nullptr;
	}

	// Paint button.
	virtual bool add(
			Game_object* obj, int mx = -1, int my = -1, int sx = -1, int sy = -1, bool dont_check = false, bool combine = false);
	virtual void remove(Game_object* obj);
	// Paint it and its contents.
	virtual void paint_elems();
	void         paint() override;
	// Close (and delete).
	void close() override;

	// update the gump, if required
	virtual void update_gump() {}

	// Can be dragged with mouse
	bool is_draggable() const override {
		return true;
	}

	// Close on end_gump_mode
	virtual bool is_persistent() const {
		return false;
	}

	virtual bool is_modal() const {
		return false;
	}

	// Show the hand cursor
	virtual bool no_handcursor() const {
		return false;
	}

	virtual bool uses_render_layer() const {
		return true;
	}

	// Gumps that paint into their own display-resolution layer (themed menus)
	// want mouse coordinates in display pixels mapped by display_to_local()
	// instead of game coordinates.
	virtual bool wants_display_coords() const {
		return false;
	}

	virtual bool display_to_local(int sx, int sy, int& lx, int& ly) const {
		lx = sx;
		ly = sy;
		return true;
	}

	// Composite order the gump manager would give a layer-backed gump at this
	// position, passed to gumps that manage their own layers.
	virtual void set_layer_z_hint(int z) {
		ignore_unused_variable_warning(z);
	}

	virtual bool     has_point(int x, int y) const;
	virtual TileRect get_rect() const;

	// Is the gump partially or completely off screen
	// Only check shape rectangle, not against the actual shape
	bool isOffscreen(bool partially = true) const;

	// Each open gump is drawn into its own overlay layer so it can be scaled
	// (like the mouse pointer) independently of the game area. The handle and
	// the game-coordinate bounds the layer buffer was built for are cached
	// here; Gump_manager owns the create/render/destroy lifecycle.
	int      render_layer = -1;
	TileRect layer_bounds{0, 0, 0, 0};

	// Themed gumps (see Gump_skin.h): while skin_pass is set, paint() draws
	// only the gump's art into the layer; the skin is the display-resolution
	// layer with the themed panel and controls, composited over it. Both
	// are owned by Gump_manager's render code; no skin when classic.
	bool                       skin_pass = false;
	std::unique_ptr<Gump_skin> skin;

	// Drawn with the menu theme when a themed menu style is chosen?
	virtual bool themable() const {
		return false;
	}

	// Paint the themed panel, texts and controls (game coordinates).
	virtual void paint_skin(Gump_skin& sk) {
		ignore_unused_variable_warning(sk);
	}

	// The standard frame of a themed window as last painted (title bar, X,
	// search box; display pixels), for the tests. False: none.
	virtual bool frame_metrics(Mui_frame_rects& out) const {
		ignore_unused_variable_warning(out);
		return false;
	}

	// The centre of the themed title bar's X in game coordinates, for the tests. False: none.
	virtual bool close_centre(int& gx, int& gy) const {
		ignore_unused_variable_warning(gx, gy);
		return false;
	}

	// Optional SECOND overlay layer + bounds, for HUD gumps that render as two
	// independently anchored parts (Face_stats mode 3: portraits split to the
	// left and right screen edges). Unused (-1) for everything else.
	int      render_layer2 = -1;
	TileRect layer_bounds2{0, 0, 0, 0};

	// Multi-part HUD rendering. Most gumps are a single part (get_dirty()).
	// A gump that returns >1 here also implements hud_part_rect() to give the
	// tight game-coordinate bounds of each part; each part is drawn into its
	// own layer and anchored to its own screen edge.
	virtual int hud_part_count() const {
		return 1;
	}

	virtual TileRect hud_part_rect(int part) {
		ignore_unused_variable_warning(part);
		return get_dirty();
	}

	// Forced anchor for a HUD part on each axis: -1 = auto-detect from the
	// content's position in the game area, 0 = start (left / top), 1 = center,
	// 2 = end (right / bottom). Default auto.
	virtual int hud_part_xanchor(int part) const {
		ignore_unused_variable_warning(part);
		return -1;
	}

	virtual int hud_part_yanchor(int part) const {
		ignore_unused_variable_warning(part);
		return -1;
	}

	int get_render_layer() const {
		return render_layer;
	}

	// Release this gump's overlay layer (safe if none). Called on destruction.
	void free_render_layer();

	// Paint the gump with its top-left temporarily shifted by (dx,dy).
	void paint_shifted(int dx, int dy) {
		const int ox = x;
		const int oy = y;
		x += dx;
		y += dy;
		paint();
		x = ox;
		y = oy;
	}

	void screen_to_local(int& sx, int& sy) const override {
		sx -= x;
		sy -= y;
	}

	void local_to_screen(int& sx, int& sy) const override {
		sx += x;
		sy += y;
	}

	virtual bool handle_kbd_event(void* ev) {
		ignore_unused_variable_warning(ev);
		return false;
	}

	// Gamepad control (Controller, part 2). A themed window says it takes
	// pad actions; Classic gumps keep the default and stay as they are.
	virtual bool pad_navigable() const {
		return false;
	}

	// Returns true when the action was used.
	virtual bool pad_action(Pad_logic::Win_action a) {
		ignore_unused_variable_warning(a);
		return false;
	}

protected:
	// For gumps used with the mouse only (paperdoll, list view): the d-pad
	// moves the cursor to the next item or button in that direction, found
	// with the gump's own find_object and on_button (else a short step), A
	// double-clicks, X presses the button and a second X lets it go (a drag),
	// B closes the gump, the page buttons turn the mouse wheel.
	bool pad_pointer_action(Pad_logic::Win_action a);

public:
};

/*
 *  A generic gump used by generic containers:
 */
class Container_gump : public Gump {
	void initialize(int shnum);    // Initialize object_area.

public:
	Container_gump(Container_game_object* cont, int initx, int inity, int shnum, ShapeFile shfile = SF_GUMPS_VGA)
			: Gump(cont, initx, inity, shnum, shfile) {
		initialize(shnum);
	}

	// Create centered.
	Container_gump(Container_game_object* cont, int shnum, ShapeFile shfile = SF_GUMPS_VGA) : Gump(cont, shnum, shfile) {
		initialize(shnum);
	}

	// This one is for cloning.
	Container_gump(Container_game_object* cont, int initx, int inity, Gump* from) : Gump(cont, initx, inity, this) {
		ignore_unused_variable_warning(from);
	}

	Gump* clone(Container_game_object* cont, int initx, int inity) override {
		return new Container_gump(cont, initx, inity, this);
	}

	// Built-in object area and checkmark position for a gump shape.
	static void get_layout(int shnum, TileRect& area, int& checkx, int& checky);
};

#endif
