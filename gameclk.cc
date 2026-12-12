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
#include "databuf.h"
#include "exult_flx.h"
#include "fnames.h"
#include "game.h"
#include "gamemap.h"
#include "gamewin.h"
#include "questlog.h"
#include "seasons.h"
#include "shadedlight.h"
#include "ucmachine.h"
#include "utils.h"

#include <algorithm>
#include <cstdlib>
#include <iostream> /* Debugging. */
#include <map>
#include <sstream>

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

/*
 *  The palettes that carry the sun's colour: the clock's day, dusk, dawn,
 *  night, overcast and fog palettes, and any blend of two of them. Light
 *  spells, candles, invisibility, infravision and the rest describe their
 *  own light.
 */
static inline bool takes_sun_tint(int pal) {
	return Palette_rules::is_mix(pal) || pal == PALETTE_DAY || pal == PALETTE_DUSK || pal == PALETTE_NIGHT
		   || pal == PALETTE_OVERCAST || pal == PALETTE_FOG;
}

static inline bool same_tint(const Sun_tint::Rgb& a, const Sun_tint::Rgb& b) {
	return a.r == b.r && a.g == b.g && a.b == b.b;
}

/*
 *  A light fade: a lamp, light spell or dungeon palette switch shown over
 *  about 0.6 s of steps instead of a cut. It runs only for that time, one
 *  event per step.
 */
class Game_clock::Light_fade : public Time_sensitive {
	constexpr static int     steps    = 18;
	constexpr static int     delay_ms = 33;
	Game_clock&              clock;
	Time_queue*              tqueue;
	Palette                  start, end;
	int                      step = 0;
	int                      to_palette;
	Sun_tint::Rgb            tint_from, tint_to;
	std::unique_ptr<Palette> current;

public:
	Light_fade(Game_clock& c, Time_queue* tq, Palette* from, int to, const Sun_tint::Rgb& t0, const Sun_tint::Rgb& t1)
			: clock(c), tqueue(tq), start(from), to_palette(to), tint_from(t0), tint_to(t1) {
		end.load_index(to);
	}

	// The palette on screen, to start another fade from.
	Palette* shown() {
		return current ? current.get() : &start;
	}

	void queue() {
		tqueue->add(Game::get_ticks() + delay_ms, this, static_cast<uintptr>(0));
	}

	void handle_event(unsigned long, uintptr) override {
		step++;
		if (step >= steps) {
			clock.end_light_fade(to_palette);    // Deletes this.
			return;
		}
		Game_window* gwin = Game_window::get_instance();
		if (gwin->get_pal()->is_faded_out()) {
			clock.end_light_fade(to_palette);
			return;
		}
		current = start.create_intermediate(end, steps, step);
		if (current) {
			Palette::set_sun_tint(Sun_tint::mix(tint_from, tint_to, static_cast<float>(step) / static_cast<float>(steps)));
			current->apply(false);
			gwin->set_painted();
		}
		queue();
	}
};

Game_clock::Game_clock(Time_queue* tq)
		: tqueue(tq), hour(6), minute(0), ticks(0), day(0), light_source_level(0), old_light_level(0), old_special_light(false),
		  old_infravision(false), old_invisible(false), dungeon(255), overcast(0), was_overcast(false), fog(0), was_foggy(false),
		  time_rate(1), mood(0), mood_fade(0), rule_target(-1), rule_fade(0), dim_max(100) {}

// The game window deletes the time queue first: only the fade itself is left to free.
Game_clock::~Game_clock() = default;

void Game_clock::cancel_light_fade() {
	if (light_fade) {
		tqueue->remove(light_fade.get());
		light_fade.reset();
	}
}

/*
 *  The fade is over: show the palette it was heading for, with the tint.
 */
void Game_clock::end_light_fade(int palette) {
	Game_window* gwin = Game_window::get_instance();
	// The fade is deleted by its own event; it is not queued now.
	light_fade.reset();
	if (sun_log) {
		std::cout << "SUN-TINT: light fade done, palette " << palette << " at " << Game::get_ticks() << std::endl;
	}
	tint_now = tint_target;
	Palette::set_sun_tint(tint_now);
	auto* pal = gwin->get_pal();
	pal->set(palette);
	if (!pal->is_faded_out()) {
		pal->apply(false);
		gwin->set_painted();
	}
}

/*
 *  The tint the clock wants now: the ramp at the time, kept to the strength,
 *  less under cloud and fog. None (stock) when the option is off, for a
 *  palette that has its own light, and when shaded light colours the sun
 *  itself.
 */
Sun_tint::Rgb Game_clock::wanted_tint() const {
	if (!sun_enabled || sun_ramp.empty() || !tint_ok || Shaded_light::get().sun_colour_wanted()) {
		return Sun_tint::Rgb{};
	}
	return Sun_tint::tint_at(sun_ramp, false, hour, minute, sun_strength, overcast > 0, fog > 0);
}

/*
 *  Tell shaded light the sun's colours (the overlay's side of the option):
 *  the sun's and the shade's, kept to the strength, as 8.8 fixed point.
 */
void Game_clock::update_sun_colour() {
	const bool on = sun_enabled && !sun_ramp.empty();
	int        gains[6];
	if (on && tint_ok) {
		Sun_tint::to_fixed(Sun_tint::tint_at(sun_ramp, false, hour, minute, sun_strength, overcast > 0, fog > 0), gains);
		Sun_tint::to_fixed(Sun_tint::tint_at(sun_ramp, true, hour, minute, sun_strength, overcast > 0, fog > 0), gains + 3);
	} else {
		std::fill(gains, gains + 6, 256);
	}
	Shaded_light::get().set_sun_colour(on, gains);
}

/*
 *  Move the applied tint towards the wanted one, and show it. A slow change
 *  (the time of day) is a step too small to see; a quick one (cloud, a lamp
 *  going out) takes a few events. immediate: at once.
 */
void Game_clock::ease_tint(bool immediate, bool show) {
	Sun_tint::Rgb next = tint_target;
	if (!immediate) {
		constexpr float most = 0.1f;
		next.r               = tint_now.r + std::clamp(tint_target.r - tint_now.r, -most, most);
		next.g               = tint_now.g + std::clamp(tint_target.g - tint_now.g, -most, most);
		next.b               = tint_now.b + std::clamp(tint_target.b - tint_now.b, -most, most);
	}
	if (same_tint(next, tint_now)) {
		return;
	}
	tint_now = next;
	Palette::set_sun_tint(tint_now);
	if (!show || light_fade) {
		return;    // Its steps, or the palette set next, show the tint.
	}
	Game_window* gwin = Game_window::get_instance();
	if (!gwin->get_pal() || gwin->get_pal()->is_faded_out()) {
		return;
	}
	if (transition && transition->get_current_palette()) {
		transition->get_current_palette()->apply(false);
	} else {
		gwin->get_pal()->apply(false);
	}
	gwin->set_painted();
}

/*
 *  Read the sun tint settings and ramp (config/video/sun_tint, then
 *  <PATCH>/sun_tint.txt over the one in exult.flx). Off: no ramp is read and
 *  the tint is none. show: put the change on screen now.
 */
void Game_clock::reload_sun_tint(bool show) {
	std::string enabled = "no";
	config->value("config/video/sun_tint/enabled", enabled, "no");
	int strength = 60;
	config->value("config/video/sun_tint/strength", strength, 60);
	std::string fade = "yes";
	config->value("config/video/sun_tint/fade", fade, "yes");
	// EXULT_SUN_TINT=off or STRENGTH[,fade|nofade] overrides the settings (dumps and tests).
	if (const char* env = std::getenv("EXULT_SUN_TINT"); env && *env) {
		const std::string text = env;
		enabled                = text == "off" ? "no" : "yes";
		if (enabled == "yes") {
			strength = std::atoi(text.c_str());
			fade     = text.find("nofade") == std::string::npos ? "yes" : "no";
		}
	}
	sun_log      = std::getenv("EXULT_SUN_TINT_LOG") != nullptr;
	sun_enabled  = enabled == "yes";
	sun_fade     = sun_enabled && fade == "yes";
	sun_strength = static_cast<float>(std::clamp(strength, 0, 100)) / 100.0f;
	sun_ramp     = Sun_tint::Ramp();
	if (sun_enabled) {
		std::string              text;
		std::vector<std::string> warnings;
		if (U7exists(PATCH_SUN_TINT)) {
			if (auto in = U7open_in(PATCH_SUN_TINT, true)) {
				std::ostringstream ss;
				ss << in->rdbuf();
				text = ss.str();
			}
		}
		if (text.empty()) {
			try {
				IExultDataSource ds(File_spec(BUNDLE_CHECK(BUNDLE_EXULT_FLX, EXULT_FLX)), EXULT_FLX_SUN_TINT_TXT);
				if (ds.good() && ds.getSize() > 0) {
					text.assign(reinterpret_cast<const char*>(ds.getPtr()), ds.getSize());
				}
			} catch (const std::exception& e) {
				std::cerr << "sun_tint.txt: cannot read the bundled ramp: " << e.what() << std::endl;
			}
		}
		std::istringstream in(text);
		sun_ramp = Sun_tint::load(in, &warnings);
		for (const auto& w : warnings) {
			std::cerr << "sun_tint.txt: " << w << std::endl;
		}
	}
	if (!sun_fade) {
		cancel_light_fade();
	}
	update_sun_colour();
	tint_target = wanted_tint();
	if (sun_log) {
		std::cout << "SUN-TINT: " << (sun_enabled ? "on" : "off") << " strength " << sun_strength << " fade " << sun_fade
				  << " rows " << sun_ramp.sun.size() << "/" << sun_ramp.shade.size() << std::endl;
	}
	if (show) {
		ease_tint(true);
	} else {
		tint_now = tint_target;
		Palette::set_sun_tint(tint_now);
	}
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
	if (previewing) {
		return;    // The preview owns the palette; end_preview() hands it back.
	}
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
	const bool light_change
			= light_sensitive
			  && (force || (light_source_level != old_light_level) || (special != old_special_light) || (new_dungeon != dungeon));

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

	// The sun's colour for the palette now in force.
	tint_ok = new_dungeon == 0 && takes_sun_tint(new_palette);
	update_sun_colour();
	tint_target = wanted_tint();
	if (!light_change) {
		cancel_light_fade();
	}
	auto apply_palette = [gwin](int palette) {
		auto* pal = gwin->get_pal();
		pal->set(palette);
		if (!pal->is_faded_out()) {
			pal->apply(false);
		}
	};
	if (invis_change || infra_change || apply_direct || gwin->get_pal()->is_faded_out()) {
		apply_direct = false;
		transition.reset();
		ease_tint(true, false);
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
		if (sun_fade && !shaded && old_palette != new_palette) {
			// A lamp or light spell: fade over about 0.6 s, from what is on screen if a fade was running.
			Palette                     from_pal;
			Palette*                    from = light_fade ? light_fade->shown() : nullptr;
			std::unique_ptr<Light_fade> next;
			if (!from) {
				from_pal.load_index(old_palette);
				from = &from_pal;
			}
			next = std::make_unique<Light_fade>(*this, tqueue, from, new_palette, tint_now, tint_target);
			cancel_light_fade();
			light_fade = std::move(next);
			light_fade->queue();
			if (sun_log) {
				std::cout << "SUN-TINT: light fade " << old_palette << " -> " << new_palette << " at " << Game::get_ticks()
						  << std::endl;
			}
			return;
		}
		cancel_light_fade();
		ease_tint(true, false);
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
 *  Show the palette for a time the clock does not have (sleep with time
 *  passing).  Mirrors set_time_palette(), but keeps its own transition and
 *  changes none of the clock's state.
 */

void Game_clock::preview_time(int h, int m, int t) {
	const Game_window* gwin = Game_window::get_instance();
	Palette*           pal  = gwin->get_pal();
	if (pal->is_faded_out()) {
		return;
	}
	if (!previewing) {
		previewing      = true;
		preview_hour    = -1;
		preview_applied = false;
		transition.reset();    // A faded-out stock jump drops it too; it would redraw the old time.
	}
	view_hour               = h;
	view_minute             = m;
	const Actor* main_actor = gwin->get_main_actor();
	if ((main_actor && main_actor->get_flag(Obj_flags::invisible)) || gwin->in_infravision()) {
		return;    // Those palettes do not depend on the time.
	}
	const bool dun = gwin->is_in_dungeon() != 0;
	if (h != preview_hour) {
		const bool cloudy = overcast > 0;
		const bool foggy  = fog > 0;
		const int  light  = light_source_level;
		const bool spec   = gwin->is_special_light();
		preview_hour      = h;
		preview_to        = get_final_palette(get_time_palette(h + 1, dun), cloudy, foggy, light, spec, false, false);
		preview_from      = get_final_palette(get_time_palette(h, dun), cloudy, foggy, light, spec, false, false);
		preview.reset();
		if (preview_from != preview_to) {
			preview = std::make_unique<Palette_transition>(preview_from, preview_to, h, 0, 0, ticks_per_minute, 60, h, 0, 0);
		}
		preview_applied = false;
	}
	if (preview) {
		preview->set_step(h, m, t);
		preview_applied = true;
	} else if (!preview_applied) {
		pal->set(preview_from);
		pal->apply(false);
		preview_applied = true;
	}
}

/*
 *  Hand the palette back to the clock.  The next palette update applies at
 *  once, which is what it does under a faded-out screen in the stock jump.
 */

void Game_clock::end_preview() {
	if (!previewing) {
		return;
	}
	previewing      = false;
	preview_applied = false;
	preview.reset();
	apply_direct = true;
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
			update_sun_colour();
			tint_target = wanted_tint();
			if (Season_system::wanted()) {
				Season_system::get().update();    // Once per game minute; nothing at all while the option is off.
			}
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
	if (!same_tint(tint_now, tint_target)) {
		ease_tint(false);    // The tint follows the time and weather in small steps.
	}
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
