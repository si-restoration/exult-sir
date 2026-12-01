/*
 *  gameclk.cc - Keep track of time.
 *
 *  Copyright (C) 2000-2022  The Exult Team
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

#include "gameclk.h"

#include "Configuration.h"
#include "actors.h"
#include "cheat.h"
#include "fnames.h"
#include "game.h"
#include "gamemap.h"
#include "gamewin.h"
#include "questlog.h"
#include "shadedlight.h"
#include "ucmachine.h"
#include "utils.h"

#include <algorithm>
#include <iostream> /* Debugging. */
#include <map>

static inline bool is_dark_palette(int pal) {
	return pal == PALETTE_DUSK || pal == PALETTE_NIGHT;
}

static inline bool is_day_palette(int pal) {
	return pal == PALETTE_DAWN || pal == PALETTE_DAY;
}

static inline int get_time_palette(int hour, bool dungeon) {
	if (dungeon || hour < 5) {
		return PALETTE_NIGHT;
	} else if (hour == 5) {
		return PALETTE_DAWN;
	} else if (hour < 20) {
		return PALETTE_DAY;
	} else if (hour == 20) {
		return PALETTE_DUSK;
	} else {
		return PALETTE_NIGHT;
	}
}

static inline int get_final_palette(int pal, bool cloudy, bool foggy, int light, bool special, bool infravision, bool invisible) {
	if (invisible) {
		return PALETTE_INVISIBLE;
	}
	if (infravision) {
		return PALETTE_DAY;
	}
	if ((light || special) && is_dark_palette(pal)) {
		// Gump mode, or light spell?
		if (special) {
			return PALETTE_SPELL;
		} else if (light < 224) {    // Seems to match original
			return PALETTE_CANDLE;
		} else if (light < 640) {    // Seems to match original
			return PALETTE_SINGLE_LIGHT;
		} else {
			return PALETTE_MANY_LIGHTS;
		}
	} else if (is_day_palette(pal)) {
		if (foggy) {
			return PALETTE_FOG;
		} else if (cloudy) {
			return PALETTE_OVERCAST;
		}
	}
	return pal;
}

/*
 *  Luminance of a palette choice (index or blend), for the player's darkness
 *  limit. Cached until the rules are loaded again (a new game or mod).
 */
static std::map<int, long> palette_luminance_cache;

static long get_palette_luminance(int choice) {
	auto&      cache = palette_luminance_cache;
	const auto found = cache.find(choice);
	if (found != cache.end()) {
		return found->second;
	}
	Palette pal;
	long    total = 0;
	try {
		pal.load_index(choice);
		for (int i = 1; i < 255; i++) {
			total += 299 * pal.get_red(i) + 587 * pal.get_green(i) + 114 * pal.get_blue(i);
		}
	} catch (...) {
		total = 0;    // Palette missing: the limit is skipped for it.
	}
	cache[choice] = total;
	return total;
}

/*
 *  Keep a rule's palette from being darker than the player allows. 'cap' is the
 *  most darkness, in percent of the stock palette's brightness, that rules may
 *  add. A blend that is too dark falls back to its brighter end first.
 */
static int limit_darkness(int choice, int slot, int cap) {
	if (cap >= 100 || choice == slot) {
		return choice;
	}
	const long stock  = get_palette_luminance(slot);
	const long target = stock * (100 - cap) / 100;
	if (stock <= 0 || get_palette_luminance(choice) >= target) {
		return choice;
	}
	if (Palette_rules::is_mix(choice)) {
		const int a = Palette_rules::mix_a(choice);
		const int b = Palette_rules::mix_b(choice);
		choice      = get_palette_luminance(a) >= get_palette_luminance(b) ? a : b;
		if (get_palette_luminance(choice) >= target) {
			return choice;
		}
	}
	const long dark = get_palette_luminance(choice);
	if (dark >= stock) {
		return choice;
	}
	// Blend towards the stock palette just enough to reach the limit.
	const long pct = std::clamp((100 * (target - dark) + (stock - dark) - 1) / (stock - dark), 1L, 100L);
	return pct >= 100 ? slot : Palette_rules::make_mix(choice, slot, static_cast<int>(pct));
}

static inline int get_weather_state(bool cloudy, bool foggy) {
	return foggy ? Palette_rules::weather_fog : (cloudy ? Palette_rules::weather_overcast : Palette_rules::weather_clear);
}

/*
 *  Ask the palette rules (if any) which palette to use for a clock slot.
 *  Light spells, candles, infravision and invisibility keep their palettes.
 *  Output: The palette to load, and the rule's fade in minutes if one matched.
 */
int Game_clock::apply_palette_rules(int slot, int hour_, int weather, bool bypass, int* fade) const {
	if (palette_rules.empty() || bypass) {
		return slot;
	}
	Game_window*           gwin = Game_window::get_instance();
	const Actor*           av   = gwin->get_main_actor();
	Palette_rules::Context ctx;
	ctx.hour    = hour_;
	ctx.map     = gwin->get_map()->get_num();
	ctx.tx      = av ? av->get_tile().tx : 0;
	ctx.ty      = av ? av->get_tile().ty : 0;
	ctx.mood    = mood;
	ctx.weather = weather;
	ctx.flag    = [gwin](int n) {
        const auto set = gwin->get_usecode()->get_global_flag(n);
        return set && *set;
	};
	const Palette_rules::Result res = palette_rules.resolve(ctx, slot);
	if (!res.matched) {
		return slot;
	}
	if (fade) {
		*fade = res.fade;
	}
	return limit_darkness(res.palette, slot, dim_max);
}

/*
 *  Read <PATCH>/palette_rules.txt, unless the option is off. Without the file
 *  there are no rules, and the clock behaves as in stock Exult.
 */
void Game_clock::load_palette_rules() {
	palette_rules.clear();
	palette_luminance_cache.clear();    // The palettes may be another game's or mod's now.
	rule_target         = -1;
	rule_fade           = 0;
	std::string enabled = "yes";
	config->value("config/video/palette_rules/enabled", enabled, "yes");
	if (enabled != "yes" || !U7exists(PATCH_PALETTE_RULES)) {
		return;
	}
	auto in = U7open_in(PATCH_PALETTE_RULES, true);
	if (!in) {
		return;
	}
	std::vector<std::string> warnings;
	palette_rules.load(*in, &warnings);
	for (const auto& w : warnings) {
		std::cerr << "palette_rules.txt: " << w << std::endl;
	}
	int cap = 100;
	config->value("config/video/palette_rules/dim/max", cap, 100);
	dim_max = std::clamp(cap, 0, 100);
}

/*
 *  Restore the mood from a saved game. The rules are not evaluated here: the
 *  Avatar and the global flags are not loaded yet, so the answer could be stale.
 *  The palette is set once the game is loaded.
 */
void Game_clock::restore_mood(int saved_mood) {
	mood      = std::clamp(saved_mood, 0, 255);
	mood_fade = 0;
}

/*
 *  Set the usecode mood used by 'mood=' rules.
 */
void Game_clock::set_mood(int new_mood, int fade_minutes) {
	new_mood = std::clamp(new_mood, 0, 255);
	if (new_mood == mood) {
		return;
	}
	mood      = new_mood;
	mood_fade = std::max(fade_minutes, 0);
	if (!palette_rules.empty()) {
		set_time_palette(false);
	}
}

/*
 *  Called once per game minute: has a flag, the Avatar's region or the mood
 *  changed the palette the rules choose?
 */
void Game_clock::check_palette_rules() {
	if (palette_rules.empty() || rule_target < 0) {
		return;
	}
	Game_window* gwin     = Game_window::get_instance();
	const Actor* main_act = gwin->get_main_actor();
	const bool   invis    = main_act && main_act->get_flag(Obj_flags::invisible);
	const bool   infra    = gwin->in_infravision();
	const bool   cloudy   = overcast > 0;
	const bool   foggy    = fog > 0;
	const int    slot     = get_final_palette(
            get_time_palette(hour + 1, gwin->is_in_dungeon() != 0), cloudy, foggy, light_source_level, gwin->is_special_light(),
            infra, invis);
	if (apply_palette_rules(slot, (hour + 1) % 24, get_weather_state(cloudy, foggy), invis || infra, nullptr) != rule_target) {
		set_time_palette(false);
	}
}

/*
 *  Set palette.
 */

void Game_clock::set_time_palette(bool force) {
	const Game_window* gwin       = Game_window::get_instance();
	const Actor*       main_actor = gwin->get_main_actor();

	// This is the information we will need to determine what palette/transition
	// we want.
	const bool invis           = main_actor && main_actor->get_flag(Obj_flags::invisible);
	// Shaded light draws the light spells and the Helm of Light's infravision
	// as lights at the Avatar and leaves the clock's palette alone.  Cheat
	// infravision and the ambient (cutscene) light stay palettes.
	const bool shaded          = Shaded_light::get().lighting_enabled();
	const bool special         = shaded ? gwin->is_ambient_light() : gwin->is_special_light();
	const bool infra           = shaded ? cheat.in_infravision() : gwin->in_infravision();
	const bool invis_change    = invis && (force || !old_invisible);
	const bool infra_change    = !main_actor || (infra && (force || !old_infravision));
	const int  new_dungeon     = gwin->is_in_dungeon();
	int        new_palette     = get_time_palette(hour + 1, new_dungeon != 0);
	int        old_palette     = get_time_palette(hour, (dungeon != 255 ? dungeon : new_dungeon) != 0);
	const bool cloudy          = overcast > 0;
	// With weather lighting, shaded light draws the fog itself.
	const bool foggy           = fog > 0 && !Shaded_light::get().weather_wanted();
	const bool weather_change  = force || (cloudy != was_overcast) || (foggy != was_foggy);
	const bool light_sensitive = force || is_dark_palette(new_palette) || is_dark_palette(old_palette);
	const bool light_change    = light_sensitive
							  && (force || (light_source_level != old_light_level)
								  || (special != old_special_light) || (new_dungeon != dungeon));

	// These are the final palettes we will use for checking.
	new_palette = get_final_palette(new_palette, cloudy, foggy, light_source_level, special, infra, invis);
	old_palette = get_final_palette(
			old_palette, was_overcast, was_foggy, old_light_level, old_special_light, old_infravision, old_invisible);

	// Palette rules from a mod, if any: they replace the palette loaded for a
	// slot, never the slot logic above.
	const int prev_target = rule_target;
	int       fade        = -1;
	if (!palette_rules.empty()) {
		old_palette = apply_palette_rules(
				old_palette, hour, get_weather_state(was_overcast, was_foggy), old_invisible || old_infravision, nullptr);
		new_palette = apply_palette_rules(new_palette, (hour + 1) % 24, get_weather_state(cloudy, foggy), invis || infra, &fade);
		rule_target = new_palette;
		if (fade >= 0) {
			rule_fade = fade;
		}
		fade      = mood_fade > 0 ? mood_fade : rule_fade;
		mood_fade = 0;
	}
	// Always update these variables.
	was_overcast      = cloudy;

	was_foggy         = foggy;
	old_light_level   = light_source_level;
	old_special_light = special;
	dungeon           = new_dungeon;
	old_invisible     = invis;
	old_infravision   = infra;

	auto apply_palette = [gwin](int palette) {
		auto* pal = gwin->get_pal();
		pal->set(palette);
		if (!pal->is_faded_out()) {
			pal->apply(false);
		}
	};
	if (invis_change || infra_change || gwin->get_pal()->is_faded_out()) {
		transition.reset();
		apply_palette(new_palette);
		return;
	}
	if (weather_change) {
		// TODO: Maybe implement smoother transition from
		// weather to/from dawn/sunrise/sundown/dusk.
		// Right now, it works like the original.
		transition
				= std::make_unique<Palette_transition>(old_palette, new_palette, hour, minute, ticks, 1, 20, hour, minute, ticks);
		return;
	}
	if (light_change) {
		transition.reset();
		apply_palette(new_palette);
		return;
	}
	if (!force && prev_target >= 0 && prev_target != new_palette && old_palette == new_palette) {
		// A rule (flag, region, mood) changed the palette. Cross-fade over its 'fade' minutes, from the
		// palette on screen if another fade was running, or switch at once if it has no fade.
		if (fade > 0) {
			Palette* shown = transition ? transition->get_current_palette() : nullptr;
			if (shown) {
				transition = std::make_unique<Palette_transition>(
						shown, new_palette, hour, minute, ticks, ticks_per_minute, fade, hour, minute, ticks);
			} else {
				transition = std::make_unique<Palette_transition>(
						prev_target, new_palette, hour, minute, ticks, ticks_per_minute, fade, hour, minute, ticks);
			}
		} else {
			transition.reset();
			apply_palette(new_palette);
		}
		return;
	}
	if (transition) {
		if (transition->set_step(hour, minute, ticks)) {
			return;
		}
		transition.reset();
	}
	if (force || old_palette != new_palette) {    // Do we have a transition?

		transition = std::make_unique<Palette_transition>(
				old_palette, new_palette, hour, minute, ticks, ticks_per_minute, 60, hour, 0, 0);
	} else {
		apply_palette(new_palette);
	}
}

/*
 *  Set palette. Used for restoring a game.
 */

void Game_clock::set_palette() {
	// Update palette to new time.
	set_time_palette(false);
}

/*
 *  Resets palette.
 */

void Game_clock::reset_palette() {
	// Forcibly update palette to new time.
	set_time_palette(true);
}

/*
 *  Set the palette for a changed light source level.
 */

void Game_clock::set_light_source_level(int lev) {
	light_source_level = lev;
	set_time_palette(false);
}

/*
 *  Cloud cover.
 */

void Game_clock::set_overcast(bool onoff) {
	overcast += (onoff ? 1 : -1);
	set_time_palette(false);    // Update palette.
}

/*
 *  Fog.
 */

void Game_clock::set_fog(bool onoff) {
	fog += (onoff ? 1 : -1);
	if (hour < 6 || hour > 20) {
		fog = 0;    // Disable fog at night???
	}
	set_time_palette(false);    // Update palette.
}

/*
 *  Decrement food level and check hunger of the party members.
 */

void Game_clock::check_hunger() const {
	Game_window* gwin = Game_window::get_instance();
	Actor*       party[9];    // Get party + Avatar.
	const int    cnt = gwin->get_party(party, 1);
	for (int i = 0; i < cnt; i++) {
		party[i]->use_food();
	}
}

static void Check_freezing() {
	Game_window* gwin = Game_window::get_instance();
	// Avatar's flag applies to party.
	const bool freeze = gwin->get_main_actor()->get_flag(Obj_flags::freeze);
	Actor*     party[9];    // Get party + Avatar.
	const int  cnt = gwin->get_party(party, 1);
	for (int i = 0; i < cnt; i++) {
		party[i]->check_temperature(freeze);
	}
}

/*
 *  Increment clock.
 *
 *  FOR NOW, skipping call to mend_npcs().  Not sure...
 */

void Game_clock::increment(int num_minutes    // # of minutes to increment.
) {
	Game_window* gwin     = Game_window::get_instance();
	const int    old_hour = hour;    // Remember current 3-hour period.
	num_minutes += 7;                // Round to nearest 15 minutes.
	num_minutes -= num_minutes % 15;
	const long new_min = minute + num_minutes;
	hour += static_cast<short>(new_min / 60);    // Update hour.
	minute = static_cast<short>(new_min % 60);
	ticks  = 0;
	day += hour / 24;    // Update day.
	hour %= 24;

	// Update palette to new time.
	set_time_palette(false);
	// Check to see if we need to update the NPC schedules.
	if (hour != old_hour) {    // Update NPC schedules.
		gwin->schedule_npcs(hour);
	}
	Quest_log::get_instance().tick();
}

/*
 *  Advance clock.
 */

void Game_clock::handle_event(
		unsigned long curtime,    // Current time of day.
		uintptr       udata       // ->game window.
) {
	auto* gwin = reinterpret_cast<Game_window*>(udata);

	const int min_old  = minute;
	const int hour_old = hour;
	// Time stopped?  Don't advance.
	if (!gwin->is_time_stopped() && !cheat.in_map_editor()) {
		ticks += time_rate;
		minute += (ticks / ticks_per_minute);
		ticks %= ticks_per_minute;
		// ++++ TESTING
		// if (Game::get_game_type() == SERPENT_ISLE)
		// Only do every minute?
		if (min_old != minute) {
			Check_freezing();
			check_palette_rules();
		}
	}

	while (minute >= 60) {    // advance to the correct hour (and day)
		minute -= 60;
		if (++hour >= 24) {
			hour -= 24;
			day++;
		}
		// Testing.
		// set_time_palette(false);
		gwin->mend_npcs();    // Restore HP's each hour.
		check_hunger();       // Use food, and print complaints.
		gwin->schedule_npcs(hour);
	}

	if (transition && !transition->set_step(hour, minute, ticks)) {
		transition.reset();
		set_time_palette(false);
	} else if (hour != hour_old) {
		set_time_palette(false);
	}

	if ((hour != hour_old) || (minute / 15 != min_old / 15)) {
		COUT("Clock updated to " << hour << ':' << minute);
	}
	Quest_log::get_instance().tick();    // Cheap; does nothing without a quests.txt.
	curtime += gwin->get_std_delay();
	tqueue->add(curtime, this, udata);
}

/*
 *  Fake an update to the next 3-hour period.
 */

void Game_clock::fake_next_period() {
	ticks  = 0;
	minute = 0;
	hour   = ((hour / 3 + 1) * 3);
	day += hour / 24;    // Update day.
	hour %= 24;
	Game_window* gwin = Game_window::get_instance();
	set_time_palette(false);
	check_hunger();
	gwin->schedule_npcs(hour);
	gwin->mend_npcs();    // Just do it once, cheater.
	COUT("The hour is now " << hour);
}
