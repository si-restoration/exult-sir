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
#ifndef AUDIOMIX_CORE_H
#define AUDIOMIX_CORE_H
#include <cstdint>
#include <string>
#include <vector>

/*
 *  The logic of music crossfades, stings and positional sound (docs/audio_mix.md).
 *  Pure: no engine, SDL or mixer types, so it is tested alone (audiomix_test).
 *  Two data files feed it, both read only when their option is on:
 *    <PATCH>/music_states.txt      track states, fade times, stings
 *    <PATCH>/positional_sound.txt  hearing range, pan width and curve
 */
namespace Audiomix {
	// ---- music_states.txt --------------------------------------------------------------------------------------------

	struct Track_range {
		int lo = 0;
		int hi = 0;
	};

	struct Music_state {
		std::string              name;
		std::vector<Track_range> tracks;    // Game track numbers (after the Black Gate to Serpent Isle conversion).
	};

	struct Fade_times {
		int out_ms = 0;    // Old track fades from full to silent.
		int in_ms  = 0;    // New track fades from silent to full.
	};

	struct Transition {
		std::string from;
		std::string to;
		Fade_times  times;
	};
	enum class Sting_kind {
		quest,    // A journal step: the quest id and its new status.
		place     // A place found on the world map.
	};

	struct Sting {
		Sting_kind  kind = Sting_kind::quest;
		std::string name;      // Quest id or place name; "*" matches any.
		std::string status;    // Quest status name (started, completed, ...); empty matches any.
		int         sfx      = -1;
		int         volume   = 100;    // Percent of the full volume.
		int         category = -1;     // Sfx_category, or -1 for the default (world).
		int         line     = 0;
	};

	struct Music_rules {
		Fade_times               defaults{800, 1200};
		std::vector<Music_state> states;
		std::vector<Transition>  transitions;
		std::vector<Sting>       stings;

		bool empty() const {
			return states.empty() && stings.empty();
		}
	};

	// Fade lengths are clamped to this range: shorter is a click, longer holds the music away.
	constexpr int min_fade_ms = 100;
	constexpr int max_fade_ms = 5000;
	// Parse the text of music_states.txt into out (replacing it). Bad lines are skipped and, if errors is given, described as
	// "source:line: reason". Returns the number of statements kept.
	int parse_music_states(
			const std::string& text, Music_rules& out, std::vector<std::string>* errors = nullptr,
			const std::string& source = "music_states.txt");
	// Name of the state a track belongs to ("" when no state lists it).
	std::string state_of(const Music_rules& rules, int track);

	// What to do when the music changes from track from to track to. Fades only when both are different tracks, the
	// states differ and a transition does not say none (out=0 in=0).
	struct Fade_plan {
		bool       fade = false;
		Fade_times times;
	};

	Fade_plan plan_transition(const Music_rules& rules, int from, int to);
	// The first sting that matches, or null.
	const Sting* find_sting(const Music_rules& rules, Sting_kind kind, const std::string& name, const std::string& status);

	/*
	 *  The fade controller: fade the old track out, switch, fade the new one in. It only holds the time arithmetic, so
	 *  a test can step it with any clock. gain() is in thousandths (1000 = the player's volume).
	 */
	class Music_fader {
	public:
		enum class Phase {
			idle,
			out,
			in
		};

		struct Step {
			int  gain       = 1000;
			bool switch_now = false;    // The old track is silent: start the new one now (at gain 0).
			bool done       = false;    // The fade is over; the gain is back at 1000.
		};

		// Start fading out from the present gain. A fade already running turns around from where it is.
		void begin(uint32_t now_ms, Fade_times times);
		// Advance to now_ms. Call every tick while active().
		Step tick(uint32_t now_ms);
		// Stop at once; gain() is 1000 again.
		void cancel();

		bool active() const {
			return phase_ != Phase::idle;
		}

		Phase phase() const {
			return phase_;
		}

		int gain() const {
			return gain_;
		}

	private:
		Phase      phase_ = Phase::idle;
		uint32_t   start_ = 0;
		int        from_  = 1000;
		int        gain_  = 1000;
		Fade_times times_{};
	};
	// ---- positional_sound.txt ----------------------------------------------------------------------------------------

	enum class Curve {
		linear,
		quadratic    // The stock shape: quiet falls off slowly near the Avatar and quickly towards the edge.
	};

	struct Positional_rules {
		int                      range_tiles  = 24;     // Beyond this many tiles nothing is heard.
		int                      pan_width    = 20;     // Tiles to the side at which a sound is fully left or right.
		int                      pan_percent  = 100;    // Strongest pan, percent of full.
		int                      lift_falloff = 8;    // Distance units (of 256) for each level of height between source and Avatar.
		Curve                    curve        = Curve::quadratic;
		std::vector<Track_range> centred;    // Sound numbers that stay centred and at full level.
		bool                     loaded = false;
	};

	int parse_positional(
			const std::string& text, Positional_rules& out, std::vector<std::string>* errors = nullptr,
			const std::string& source = "positional_sound.txt");
	bool is_centred(const Positional_rules& rules, int sfx);

	// The mixer's two numbers for a source. distance 0..256 (257 or more: not heard), balance -256 (left) .. 256 (right).
	struct Placement {
		int distance = 0;
		int balance  = 0;
	};

	// dx, dy: tiles from the Avatar to the source (east and south positive). dlift: source lift minus Avatar lift.
	Placement place_sound(const Positional_rules& rules, int dx, int dy, int dlift);
	// Stock Exult's own numbers for a source dx, dy tiles from the centre of the screen and the given lifts (the formula of
	// Audio::get_2d_position_for_tile), so the option-off path and a test can compare.
	Placement stock_placement(int dx, int dy, int source_lift, int listener_lift);
}    // namespace Audiomix
#endif
