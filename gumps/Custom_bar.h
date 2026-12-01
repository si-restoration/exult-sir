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
#ifndef CUSTOM_BAR_H
#define CUSTOM_BAR_H
#include "Bar_dock.h"
#include "Quick_slots.h"
#include "ShortcutBar_gump.h"
#include "Shortcut_layout.h"
#include "Tools_model.h"

#include <string>
#include <vector>
class Actor;

/*
 *  The customisable shortcut bar. It is Exult's own shortcut bar with the
 *  player's choices applied: it takes the place of the stock bar's
 *  g_shortcutBar object while "Customise" is on for the game (Options >
 *  Shortcut bar), so every place that hides, shows or refreshes the stock bar
 *  does the same for it. With it off, the stock bar is created and drawn
 *  exactly as before.
 *
 *  Four zones, left to right: Menu (Save / Load, Options, Cheats), Game
 *  functions (map, journal, inventory, combat), Gameplay (watch, sextant,
 *  keyring, spellbook, abacus; carried, or greyed out) and eight Quick slots
 *  on keys 1-8 for the selected party member. The player picks the icon of
 *  each slot of the first three zones in Options. The bar is dragged by its
 *  grip, clamped to the game area, and its place is remembered per game area.
 *
 *  Floating (config/shortcutbar/<game>/mode, off by default): the bar docks to
 *  any of four edges (vertical on the left and right), snaps to an edge when
 *  dropped near it, and moves with the keyboard or pad (SHORTCUT_BAR_MOVE).
 *  Fixed, the default, is the single top strip with its grip, as before.
 *
 *  It draws only on change. A change is an event: an item entering or leaving
 *  a pack, a party change, another character selected, a slot assigned, a
 *  drag, a resize, a style change or a setting applied. Nothing polls.
 */
class Custom_bar : public ShortcutBar_gump {
public:
	// One thing on the bar you can click.
	struct Button {
		int         zone  = 0;
		int         index = 0;    // position in the zone; QUICK: the slot 0-7, or -1 for the character button
		std::string id;           // the item id, "" for quick slots
		std::string label;
		int         shape  = 0;    // -1: no art (a glyph or an empty slot)
		int         frame  = 0;
		int         file   = 1;    // ShapeFile of the art
		int         glyph  = 0;    // 1: options, 2: cheats, 3: character
		bool        greyed = false;
		int         count  = 0;
		std::string key;       // QUICK: the key that uses it
		std::string action;    // the shortcut bar action, or "@options" / "@cheats"
		int         activate_shape = -1;
		TileRect    rect;
	};

	Custom_bar();
	~Custom_bar() override;
	// The running bar, or null when the stock bar (or none) is on screen.
	static Custom_bar* get();
	// The game's key in the config: "bg", "si" or "other".
	static std::string game_name();
	// Customise is on for this game.
	static bool wanted();
	// Make g_shortcutBar match the settings: build or remove the custom bar and put the stock bar back.
	// Call it after a setting changed.
	static void sync();
	// The bar is on screen with its quick slots showing, so keys 1-8 are the slots.
	static bool quick_keys_active();
	static bool visible();
	// Ctrl-click on a spell while the quick slots show: the spell fills the first free slot (true). Otherwise false,
	// and the spellbook casts as in stock Exult.
	static bool capture_spell(int spell);
	// An item dropped at gump point (x, y) on a quick slot while the quick slots show: the slot takes it (true).
	// Otherwise false, and the drop goes on as in stock Exult.
	static bool capture_drop(int x, int y, int shape, int frame);
	// Load or save the quick slot assignments (<GAMEDAT>/shortcutbar.dat).
	static void         load_slots();
	static void         save_slots();
	static Quick_slots& slot_store();
	// ---- the contract the controller and the tests read ----
	void                   refresh();    // Mark it changed (cheap); the next update rebuilds.
	bool                   use_quick(int slot);
	std::vector<Slot_view> quick_view();
	int                    selected_npc() const;
	void                   select_member(int npc);    // Follow another party member (-1: follow the camera).
	void                   next_member();

	const std::vector<Button>& buttons() const {
		return all;
	}

	// Focus: next and previous button, then activate. enter_focus() gives the bar the keyboard and pad.
	void focus_move(int delta);

	int focus_index() const {
		return focus;
	}

	bool activate_focus();
	bool click_button(int index);
	void enter_focus();
	void leave_focus();

	bool has_focus() const {
		return focused;
	}

	// Assigning: a slot of the selected character.
	bool assign_item(int slot, int shape, int frame);
	bool assign_spell(int slot, int spell);
	void clear_slot(int slot);
	int  slot_at(int gx, int gy) const;    // The quick slot under a game point, else -1.

	// Place: where the bar is, in game pixels, and moving it.
	const TileRect& bar_rect() const {
		return bar;
	}

	void move_to(int gx, int gy, bool remember);

	// Floating mode: the bar is docked to an edge (placing it, in the config, and laying it out again), and
	// a drop snaps to an edge or keeps the place (a fixed bar just keeps it).
	bool floating_mode() const {
		return floating;
	}

	bool vertical() const {
		return floating && Bar_dock::is_vertical(edge);
	}

	void dock_to(Bar_dock::Edge e);
	void end_move();
	// Keyboard and pad move mode (SHORTCUT_BAR_MOVE): arrows nudge by a cell, drop (and snap) or cancel.
	bool begin_move();

	bool moving_bar() const {
		return moving;
	}

	void nudge_move(int dx, int dy);
	void drop_move();
	void cancel_move();
	// Whether the next render has to repaint, and a note that it did.
	bool needs_render() const;
	void render_done();

	bool needs_layer_render() const override {
		return needs_render();
	}

	void layer_rendered() override;

	int paint_count() const {
		return paints;
	}

	// Headless test commands (shortbar ...); false if cmd is not one. Reached only from a Mui_selftest script.
	static bool run_command(const std::string& cmd, const std::string& rest);
	// Gump / ShortcutBar_gump
	void     paint() override;
	void     update_gump() override;
	TileRect get_rect() const override;
	bool     has_point(int x, int y) const override;
	int      handle_event(SDL_Event* event) override;
	bool     handle_motion(SDL_Event* event) override;
	void     check_for_updates(int shnum) override;
	bool     handle_kbd_event(void* ev) override;
	bool     pad_navigable() const override;
	bool     pad_action(Pad_logic::Win_action a) override;

private:
	std::vector<Tools_slot> tools;
	std::vector<Button>     all;
	Tools_table             table;
	TileRect                bar{0, 0, 0, 0};
	TileRect                grip{0, 0, 0, 0};
	std::vector<TileRect>   dividers;
	Bar_layout::Area        area;
	std::string             style_name;
	int                     focus      = -1;
	int                     pressed    = -1;
	int                     chosen_npc = -1;
	int                     paints     = 0;
	bool                    repaint    = true;
	bool                    focused    = false;
	bool                    dragging   = false;
	bool                    moved      = false;
	int                     grab_x     = 0;
	int                     grab_y     = 0;
	int                     geometry   = 0;    // a signature of the last render, to repaint on a resize
	int                     laid_out   = 0;    // the same, of the last layout
	// The player's choices, read from the config.
	std::vector<std::string> zone_items[Bar_layout::icon_zones];
	bool                     quick_on = false;
	Bar_layout::Place        place    = Bar_layout::Place::own;
	Bar_layout::Point        own_pos;    // game pixels relative to the area, when the player placed it
	bool                     has_own = false;
	// Floating mode (v2): settings, and the state kept while the keys or pad move the bar.
	bool                     floating   = false;
	bool                     snap_on    = true;
	Bar_dock::Edge           edge       = Bar_dock::Edge::top;
	int                      edge_seen  = -1;    // the edge last read from the config (-1: none yet)
	bool                     moving     = false;
	Bar_layout::Place        move_place = Bar_layout::Place::own;
	Bar_dock::Edge           move_edge  = Bar_dock::Edge::top;
	Bar_layout::Point        move_pos;
	bool                     move_has_own = false;
	void                     load_table();
	void                     load_choices();
	void                     rebuild();
	void                     layout();
	int                      hit(int gx, int gy) const;
	int                      geometry_signature() const;
	void                     set_backing();
};
#endif
