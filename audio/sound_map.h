/*
 *  Copyright (C) 2026  The Exult Team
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
 *  Foundation, Inc., 59 Temple Place - Suite 330, Boston, MA  02111-1307, USA.
 */

#ifndef SOUND_MAP_H
#define SOUND_MAP_H

#include <functional>
#include <string>

/*
 *  A data driven table that remaps the sound effect number the engine is
 *  about to play. A mod ships <PATCH>/sound_map.txt (see docs/sound_map.md).
 *  This class knows events and numbers only. It has no game specific code and
 *  does not depend on the rest of the engine, so it can be tested alone.
 */

enum class Sfx_event {
	Any,
	Usecode,         // intrinsic play_sound_effect
	Usecode_item,    // intrinsic play_sound_effect2
	Script,          // usecode script 'sfx' opcode
	Egg,             // sound egg
	Shape_sfx,       // animated shape sound
	Swing,           // weapon swing / monster attack
	Hit,             // a blow lands
	Hit_layer,       // extra sound on top of a hit (e.g. armour)
	Deflect,         // armour deflects a blow
	Gump_open,
	Gump_close,
	Page_turn,
	Engine,          // other numbered engine sounds
	Usecode_call,    // the engine enters usecode function fn (no sound call needed); see docs/sound_map.md
	Usecode_click,    // click_on_item returns a chosen target to usecode function fn; target is its shape
	Item_say,         // a text bubble is shown over an object (usecode item_say, or the script say opcode); shape = the speaker
	Count_
};
// Volume categories: one player volume each (see sound_categories.h). The names are the config keys
// config/audio/categories/<name> and the rule key category=<name>.
enum class Sfx_category {
	Combat,
	Interface,
	Ambience,
	World,
	Magic,
	Count_
};

enum class Sfx_gump {
	None_ = -1,
	Container,
	Paperdoll,
	Stats,
	Combat_stats,
	Spellbook,
	Spellscroll,
	Jawbone,
	Book,
	Scroll,
	Sign,
	Notebook,
	Count_
};

// Where in the engine an Engine (or Deflect, Script) sound was asked for, when the sound number alone does not say.
// Rules name it with site=<name>. See docs/sound_map.md.
enum class Sfx_site {
	None_ = -1,
	Gump_button,       // a button of a window pushed
	Pickup_refused,    // an object that cannot be picked up
	Drop_refused,      // a drop that is refused
	Drop_gump,         // an object set down in a window
	Drop_map,          // an object set down on the ground
	Ready_drop,        // a readied item dropped to the floor for lack of room
	Schedule,          // a schedule (forge, loom, mine, work) at its task
	Guard_hammer,      // the hammer of a guard on patrol
	Deflect_actor,     // a blow that does no damage to a character
	Deflect_object,    // a blow that does no damage to an object
	Count_
};
// Everything a hook knows about the sound it is about to play. -1 = unknown.
struct Sfx_ctx {
	Sfx_event event         = Sfx_event::Any;
	int       sfx           = -1;
	int       shape         = -1;
	int       frame         = -1;
	int       fn            = -1;    // running usecode function id
	int       weapon        = -1;
	int       ammo          = -1;
	int       target        = -1;    // target shape
	int       armour        = -1;    // worn armour shape
	int       gump_kind     = -1;    // Sfx_gump
	int       gump_shape    = -1;
	int       tx            = -1;
	int       ty            = -1;
	int       dir           = 0;     // page turn: 1 next, -1 previous
	int       site          = -1;    // Sfx_site, or -1 when the hook does not say
	int       category      = -1;    // Sfx_category, or -1 = from the table in sound_categories.cc
};

struct Sfx_result {
	int         sfx            = -1;
	int         volume_percent = 100;
	bool        silent         = false;    // rule said 'none'
	bool        mapped         = false;    // a rule matched
	int         line           = 0;        // line of the winning rule
	int         category       = 0;        // Sfx_category: the rule's category=, else ctx.category, else the table
};

class Sound_map {
public:
	// Checks that a rule target can be played. May be empty (then all pass).
	using Target_check = std::function<bool(int)>;

	// Replace the table with the contents of text. game_name is "bg" or "si"
	// (any other value only loads files with no, or "any", game line).
	// Messages for bad lines go to stderr as SOUNDMAP: source:line: reason.
	// Returns the number of rules loaded.
	static int load_text(const std::string& text, const std::string& game_name, const Target_check& check, const std::string& source = "sound_map.txt");
	static void clear();

	// Remap the sound in ctx. Identity if disabled, no map or no match.
	static Sfx_result resolve(const Sfx_ctx& ctx);
	// For events stock plays nothing for: true only if a rule matches.
	static bool find_layer(const Sfx_ctx& ctx, Sfx_result& out);

	static void set_enabled(bool ena);
	static bool enabled();
	// True when a rule file was loaded.
	static bool has_map();
	static const std::string& mod_name();
	static int rule_count();
	static bool tracing();    // EXULT_SFX_TRACE set
	static bool               tracing_categories();    // EXULT_SFX_TRACE=2: trace lines also name the category and its percent

	// True when at least one event=usecode_call rule is loaded. One inline test per usecode function entry.
	static bool has_call_rules() {
		return call_rules;
	}

	// True when at least one event=usecode_click rule is loaded. One inline test per click_on_item.
	static bool has_click_rules() {
		return click_rules;
	}

	// True when at least one event=item_say rule is loaded. One inline test per text bubble.
	static bool has_say_rules() {
		return say_rules;
	}

	// Test hook: when >= 0, the clock (in milliseconds) that gap= uses instead of the real one.
	static void               set_test_clock(long ms);
	static const char* event_name(Sfx_event e);
	static const char*        site_name(Sfx_site s);

private:
	static inline bool call_rules  = false;
	static inline bool click_rules = false;
	static inline bool say_rules   = false;
};

#endif
