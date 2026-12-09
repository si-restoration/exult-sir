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
#ifndef AUDIOMIX_H
#define AUDIOMIX_H
#include "audiomix_core.h"

#include <memory>
#include <set>
#include <string>
class MyMidiPlayer;
class Tile_coord;

/*
 *  Music crossfades, stings and positional sound inside the engine (docs/audio_mix.md). The logic is in audiomix_core.
 *  This class reads the two options and the two data files, drives the fade from the time queue (an entry exists only
 *  while a fade runs, so nothing polls) and gives Audio the numbers for a sound at a tile.
 *  Option off, or its data file missing: every call here says "stock" and changes nothing.
 */
class Audio_mix {
public:
	static Audio_mix& get();
	~Audio_mix();
	// Read config/audio/crossfade/enabled, config/audio/positional/enabled and, for each that is on, its data file.
	// Called when the sound system starts a game and when an option row is applied. Cancels a fade in progress.
	void load();

	bool crossfade_active() const {
		return crossfade_on && !music.empty();
	}

	bool positional_active() const {
		return positional_on && positional.loaded;
	}

	const Audiomix::Music_rules& music_rules() const {
		return music;
	}

	const Audiomix::Positional_rules& positional_rules() const {
		return positional;
	}

	// ---- music -------------------------------------------------------------------------------------------------
	// A request to start track num from the main music flex. Returns true when a fade took it over (the track is
	// started later, at the end of the fade out); false means play it the stock way now.
	bool start_music(int num, bool repeat);
	// Stop a fade and put the music volume back. Audio calls this before it stops or starts music itself.
	void cancel_fade();

	bool fading() const {
		return fader.active();
	}

	int fade_gain() const {
		return fader.gain();
	}

	// ---- stings ------------------------------------------------------------------------------------------------
	// A journal step (status is the quest status name) or a place found. Plays the sting a rule names, if any.
	// Returns the sound's channel or -1.
	int sting_quest(const std::string& id, const std::string& status);
	int sting_place(const std::string& name);
	// ---- positional sound --------------------------------------------------------------------------------------
	// The mixer's distance and balance for sound sfx at tile, from the Avatar. False: use the stock numbers.
	// centred is set when the data keeps this sound centred and at full level.
	bool place(int sfx, const Tile_coord& tile, int& distance, int& balance, bool& centred);
	// A channel that plays centred: remember it so a later update keeps it centred.
	void note_centred(int channel);
	bool is_centred_channel(int channel);
	// For the selftest: the model's numbers for a source dx, dy tiles from the Avatar (no game needed).
	Audiomix::Placement model_placement(int dx, int dy, int dlift) const;
	// ---- the fade's own clock ----------------------------------------------------------------------------------
	void on_tick(uint32_t now_ms);

	// For loops that hold the game and do not run the time queue (the Enhanced and Modern conversation window, modal
	// windows): steps a running fade when its tick is due. One flag test when no fade runs.
	static void pump(uint32_t now_ms) {
		Audio_mix& m = get();
		if (m.fader.active() && static_cast<int32_t>(now_ms - m.next_tick) >= 0) {
			m.pump_tick(now_ms);
		}
	}

private:
	Audio_mix();
	class Timer;

	struct Pending {
		int  num    = -1;
		bool repeat = false;
	};

	bool                       crossfade_on  = false;
	bool                       positional_on = false;
	Audiomix::Music_rules      music;
	Audiomix::Positional_rules positional;
	Audiomix::Music_fader      fader;
	Pending                    pending;
	std::unique_ptr<Timer>     timer;
	std::set<int>              centred_channels;
	MyMidiPlayer*              midi_player() const;
	uint32_t                   next_tick = 0;    // When the fade's next step is due.
	void                       schedule(uint32_t now_ms);
	void                       pump_tick(uint32_t now_ms);
	void                       end_fade();
	int                        play_sting(const Audiomix::Sting* s);
};
#endif
