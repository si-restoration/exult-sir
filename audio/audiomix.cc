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
#ifdef HAVE_CONFIG_H
#	include <config.h>
#endif
#include "audiomix.h"

#include "Audio.h"
#include "AudioMixer.h"
#include "Configuration.h"
#include "Midi.h"
#include "actors.h"
#include "databuf.h"
#include "fnames.h"
#include "game.h"
#include "gamewin.h"
#include "tiles.h"
#include "tqueue.h"
#include "utils.h"

#include <cstdlib>
#include <iostream>
using std::cerr;
using std::cout;
using std::endl;

namespace {
	// The fade steps at this interval while it runs; the time queue has no entry the rest of the time.
	constexpr uint32_t tick_ms = 40;
	// Up to this many remembered centred channels before finished ones are dropped.
	constexpr size_t centred_keep = 64;

	bool option_on(const char* key) {
		std::string v;
		config->value(key, v, "no");
		return v == "yes";
	}

	// The text of <PATCH>/name, or false.
	bool read_patch_text(const char* name, std::string& text) {
		if (!U7exists(name)) {
			return false;
		}
		IFileDataSource source(name);
		if (!source.good()) {
			return false;
		}
		const size_t size = source.getSize();
		if (size > 1024 * 1024) {
			cerr << "AUDIOMIX: " << name << " is too large, ignored" << endl;
			return false;
		}
		const auto data = source.readN(size);
		text.assign(reinterpret_cast<const char*>(data.get()), size);
		return true;
	}
}    // namespace

class Audio_mix::Timer : public Time_sensitive {
public:
	void handle_event(unsigned long curtime, uintptr /*udata*/) override {
		Audio_mix::get().on_tick(static_cast<uint32_t>(curtime));
	}
};

Audio_mix::Audio_mix()  = default;
Audio_mix::~Audio_mix() = default;

Audio_mix& Audio_mix::get() {
	static Audio_mix instance;
	return instance;
}

MyMidiPlayer* Audio_mix::midi_player() const {
	Audio* audio = Audio::get_ptr();
	return audio ? audio->get_midi() : nullptr;
}

void Audio_mix::load() {
	cancel_fade();
	music      = Audiomix::Music_rules();
	positional = Audiomix::Positional_rules();
	centred_channels.clear();
	crossfade_on  = option_on("config/audio/crossfade/enabled");
	positional_on = option_on("config/audio/positional/enabled");
	std::string              text;
	std::vector<std::string> errors;
	if (crossfade_on && read_patch_text("<PATCH>/music_states.txt", text)) {
		const int n = Audiomix::parse_music_states(text, music, &errors, "music_states.txt");
		cout << "Audio mix: " << n << " music statements loaded from music_states.txt" << endl;
		for (const auto& e : errors) {
			cerr << "AUDIOMIX: " << e << endl;
		}
	}
	errors.clear();
	if (positional_on && read_patch_text("<PATCH>/positional_sound.txt", text)) {
		const int n = Audiomix::parse_positional(text, positional, &errors, "positional_sound.txt");
		cout << "Audio mix: " << n << " positional statements loaded from positional_sound.txt" << endl;
		for (const auto& e : errors) {
			cerr << "AUDIOMIX: " << e << endl;
		}
	}
}

void Audio_mix::schedule(uint32_t now_ms) {
	Game_window* gwin = Game_window::get_instance();
	if (!gwin) {
		return;
	}
	if (!timer) {
		timer = std::make_unique<Timer>();
		timer->set_always(true);    // The music fades while the game is paused too.
	}
	next_tick = now_ms + tick_ms;
	if (!timer->in_queue()) {
		gwin->get_tqueue()->add(next_tick, timer.get(), static_cast<uintptr>(0));
	}
}

void Audio_mix::pump_tick(uint32_t now_ms) {
	// A loop that holds the game stepped the fade: drop the queue entry, so the step is not made twice.
	Game_window* gwin = Game_window::get_instance();
	if (timer && timer->in_queue() && gwin) {
		gwin->get_tqueue()->remove(timer.get());
	}
	on_tick(now_ms);
}

bool Audio_mix::start_music(int num, bool repeat) {
	if (!crossfade_active()) {
		return false;
	}
	if (std::getenv("EXULT_AUDIOMIX_TRACE")) {
		cerr << "AUDIOMIX-START track=" << num << " fading=" << fader.active() << " pending=" << pending.num << endl;
	}
	MyMidiPlayer* midi = midi_player();
	Game_window*  gwin = Game_window::get_instance();
	if (!midi || !gwin) {
		return false;
	}
	// A fade whose queue entry is gone (the queue was cleared by a load) is dropped before anything else.
	if (fader.active() && !(timer && timer->in_queue())) {
		cancel_fade();
	}
	const uint32_t now = Game::get_ticks();
	if (fader.active()) {
		if (pending.num == num) {
			pending.repeat = repeat;
			return true;
		}
		if (fader.phase() == Audiomix::Music_fader::Phase::out) {
			if (num == midi->get_current_track()) {
				// The track that is fading out is asked for again: keep it, at full volume.
				cancel_fade();
				return false;
			}
			// The old track is still fading out: the latest request is the one to start.
			pending.num    = num;
			pending.repeat = repeat;
			return true;
		}
		// The new track is fading in: it is the one now playing.
		const Audiomix::Fade_plan plan = Audiomix::plan_transition(music, pending.num, num);
		if (!plan.fade) {
			cancel_fade();
			return false;
		}
		pending.num    = num;
		pending.repeat = repeat;
		fader.begin(now, plan.times);
		schedule(now);
		return true;
	}
	const int current = midi->get_current_track();
	if (current < 0 || current == num) {
		return false;
	}
	const Audiomix::Fade_plan plan = Audiomix::plan_transition(music, current, num);
	if (!plan.fade) {
		return false;
	}
	pending.num    = num;
	pending.repeat = repeat;
	fader.begin(now, plan.times);
	schedule(now);
	return true;
}

void Audio_mix::on_tick(uint32_t now_ms) {
	if (!fader.active()) {
		return;
	}
	MyMidiPlayer* midi = midi_player();
	if (!midi) {
		cancel_fade();
		return;
	}
	const Audiomix::Music_fader::Step step = fader.tick(now_ms);
	midi->set_music_gain(step.gain);
	static const bool trace = std::getenv("EXULT_AUDIOMIX_TRACE") != nullptr;
	if (trace) {
		cerr << "AUDIOMIX-FADE ms=" << now_ms << " gain=" << step.gain << (step.switch_now ? " switch" : "")
			 << (step.done ? " done" : "") << endl;
	}
	if (step.switch_now) {
		// The old track is silent. Start the new one at gain 0 (set above) and let it come in.
		if (!midi->start_music(pending.num, pending.repeat, MyMidiPlayer::Force_None, MAINMUS)) {
			cancel_fade();
			return;
		}
	}
	if (step.done) {
		end_fade();
	} else {
		schedule(now_ms);
	}
}

void Audio_mix::end_fade() {
	pending = Pending();
}

void Audio_mix::cancel_fade() {
	if (!fader.active() && pending.num < 0) {
		return;
	}
	if (std::getenv("EXULT_AUDIOMIX_TRACE")) {
		cerr << "AUDIOMIX-CANCEL pending=" << pending.num << endl;
	}
	Game_window* gwin = Game_window::get_instance();
	if (timer && timer->in_queue() && gwin) {
		gwin->get_tqueue()->remove(timer.get());
	}
	fader.cancel();
	pending = Pending();
	if (MyMidiPlayer* midi = midi_player()) {
		midi->set_music_gain(1000);
	}
}

int Audio_mix::play_sting(const Audiomix::Sting* s) {
	if (!s) {
		return -1;
	}
	Audio* audio = Audio::get_ptr();
	if (!audio) {
		return -1;
	}
	const int category = s->category >= 0 ? s->category : static_cast<int>(Sfx_category::World);
	return audio->play_engine_sfx(s->sfx, nullptr, AUDIO_MAX_VOLUME * s->volume / 100, 0, -1, category);
}

int Audio_mix::sting_quest(const std::string& id, const std::string& status) {
	if (!crossfade_active()) {
		return -1;
	}
	return play_sting(Audiomix::find_sting(music, Audiomix::Sting_kind::quest, id, status));
}

int Audio_mix::sting_place(const std::string& name) {
	if (!crossfade_active()) {
		return -1;
	}
	return play_sting(Audiomix::find_sting(music, Audiomix::Sting_kind::place, name, ""));
}

Audiomix::Placement Audio_mix::model_placement(int dx, int dy, int dlift) const {
	return Audiomix::place_sound(positional, dx, dy, dlift);
}

bool Audio_mix::place(int sfx, const Tile_coord& tile, int& distance, int& balance, bool& centred) {
	centred = false;
	if (!positional_active()) {
		return false;
	}
	if (Audiomix::is_centred(positional, sfx)) {
		distance = 0;
		balance  = 0;
		centred  = true;
		return true;
	}
	Game_window* gwin   = Game_window::get_instance();
	Main_actor*  avatar = gwin ? gwin->get_main_actor() : nullptr;
	if (!avatar) {
		return false;
	}
	const Tile_coord          at = avatar->get_tile();
	const Audiomix::Placement p  = Audiomix::place_sound(
            positional, Tile_coord::delta(at.tx, tile.tx), Tile_coord::delta(at.ty, tile.ty), tile.tz - at.tz);
	distance = p.distance;
	balance  = p.balance;
	return true;
}

void Audio_mix::note_centred(int channel) {
	if (channel < 0) {
		return;
	}
	if (centred_channels.size() >= centred_keep) {
		Pentagram::AudioMixer* mixer = Pentagram::AudioMixer::get_instance();
		for (auto it = centred_channels.begin(); it != centred_channels.end();) {
			it = (mixer && mixer->isPlaying(*it)) ? std::next(it) : centred_channels.erase(it);
		}
	}
	centred_channels.insert(channel);
}

bool Audio_mix::is_centred_channel(int channel) {
	return centred_channels.count(channel) != 0;
}
