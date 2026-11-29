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

#ifndef MUI_TOOLS_BAR_H
#define MUI_TOOLS_BAR_H

#include "Quick_slots.h"
#include "ShortcutBar_gump.h"
#include "Tools_model.h"

#include <string>
#include <vector>

class Actor;
class Game_object;

/*
 *  The Tools bar: one strip at the bottom edge of the game area, drawn over
 *  it (the game area does not shrink), in the Enhanced and Modern styles. It
 *  replaces the stock shortcut bar there: it is the shortcut bar's
 *  g_shortcutBar object, so every place that hides, shows or refreshes the
 *  stock bar (cutscenes, conversations, party changes) does the same for it.
 *
 *  Four parts, left to right: GAME (save or menu, map, journal), PARTY
 *  (inventory, spellbook, combat), TOOLS (what toolbar_items.txt lists, greyed
 *  out until a party member carries it) and QUICK (eight slots for the
 *  selected party member, keys 1-8).
 *
 *  It draws only on change. A change is an event: an item entering or leaving
 *  a pack, a party change, another character selected, a slot assigned, the
 *  clock's minute (the watch readout), a resize or a theme change. Nothing
 *  polls per frame.
 */
class Mui_tools_bar : public ShortcutBar_gump {
public:
	// The four parts of the strip.
	enum class Part {
		game,
		party,
		tools,
		quick
	};

	// One thing on the strip you can click.
	struct Button {
		Part part = Part::game;
		int index = 0;    // TOOLS: index into slots(); QUICK: slot 0-7, or -1 for the character button; GAME and PARTY: position in
						  // the part
		std::string label;    // what the tooltip says (the item or action name)
		std::string tooltip;
		int         shape  = 0;
		int         frame  = 0;
		int         file   = 1;    // ShapeFile of the art (see the stock bar's shapefile_type)
		bool        greyed = false;
		int         count  = 0;
		std::string readout;    // text drawn beside it
		std::string key;        // QUICK: the key that uses it
		std::string action;     // GAME and PARTY: the shortcut bar action
		int         activate_shape = -1;
		TileRect    rect;
	};

	Mui_tools_bar();
	~Mui_tools_bar() override;

	// The running bar, or null when the stock bar (or none) is on screen.
	static Mui_tools_bar* get();
	// config/video/toolbar/enabled is yes and the menu style is Enhanced or Modern.
	static bool wanted();
	// Make g_shortcutBar match the settings: build or remove the Tools bar and put the
	// stock bar back when it is off. Call it after a setting or the style changed.
	static void sync();
	// The bar is on screen and may take quick keys.
	static bool quick_keys_active();
	static bool visible();
	// Load or save the slot assignments (<GAMEDAT>/toolbar.dat).
	static void         load_slots();
	static void         save_slots();
	static Quick_slots& slot_store();

	// ---- the contract the controller and the tests read ----
	void refresh();    // Mark it changed (cheap); the next update rebuilds.

	const std::vector<Tools_slot>& slots() const {
		return tools;
	}

	bool                   use_slot(int index);    // A TOOLS slot, as a double-click.
	bool                   use_quick(int slot);    // A quick slot of the selected character.
	std::vector<Slot_view> quick_view();
	const Quick_slots&     quick() const;
	int                    selected_npc() const;
	void                   select_member(int npc);    // Follow another party member (-1: follow the camera).
	void                   next_member();             // The QUICK part's character button: the next party member.

	const std::vector<Button>& buttons() const {
		return all;
	}

	// Focus movement alone: next and previous button, then activate.
	void focus_move(int delta);

	int focus_index() const {
		return focus;
	}

	bool activate_focus();
	bool click_button(int index);
	// Assigning: a slot of the selected character.
	bool assign_item(int slot, int shape, int frame);
	bool assign_spell(int slot, int spell);
	void clear_slot(int slot);
	int  slot_at(int gx, int gy) const;    // The quick slot under a game point, else -1.
	// Whether the next render has to repaint, and a note that it did.
	bool needs_render() const;
	void render_done();

	bool needs_layer_render() const override {
		return needs_render();
	}

	void layer_rendered() override;
	// The layer alpha for config/video/toolbar/opacity.
	unsigned char layer_alpha() const;
	std::string   describe_button(int index) const;

	int paint_count() const {
		return paints;
	}

	// Headless test commands (toolsbar ...); false if cmd is not one. Reached only from a Mui_selftest script.
	static bool run_command(const std::string& cmd, const std::string& rest);

	// Gump / ShortcutBar_gump
	void     paint() override;
	void     update_gump() override;
	TileRect get_rect() const override;
	bool     has_point(int x, int y) const override;
	int      handle_event(SDL_Event* event) override;
	void     check_for_updates(int shnum) override;
	void     on_clock_minute() override;

private:
	std::vector<Tools_slot> tools;
	std::vector<Button>     all;
	Tools_table             table;
	TileRect                bar;
	int                     focus      = -1;
	int                     pressed    = -1;
	int                     chosen_npc = -1;
	int                     paints     = 0;
	bool                    repaint    = true;
	int                     geometry   = 0;    // a signature of the last layout, to repaint on a resize
	bool                    has_watch  = false;

	void rebuild();
	void layout();
	void load_table();
	int  hit(int gx, int gy) const;
	int  geometry_signature() const;
};

#endif
