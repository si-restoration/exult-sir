/**
 ** sleep_time.cc - Sleep with time passing: the night goes by in view.
 **/
/*  Copyright (C) 2026  The Exult Team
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

#include "sleep_time.h"

#include "Configuration.h"
#include "actors.h"
#include "game.h"
#include "gameclk.h"
#include "gamewin.h"
#include "party.h"
#include "sleep_time_core.h"
#include "tqueue.h"
#include "ucsched.h"

#include <algorithm>
#include <string>
#include <vector>

static_assert(Sleep_time_core::ticks_per_minute == ticks_per_minute, "sleep_time_core must use the game's ticks per minute");

namespace {
	constexpr long step_ms     = 20;      // Time between palette updates.
	constexpr long max_step_ms = 100;     // Longest time one step may count (a paused game must not skip the lapse).
	constexpr long hurry_grace = 1000;    // A click this soon is probably the one that ended "Pleasant dreams".
	constexpr long hurry_ms    = 800;     // How long a hurried lapse takes to finish.

	// A script that was queued by the sleep usecode, put back after the lapse.
	struct Held_script {
		Game_object_weak owner;
		Usecode_script*  script;    // Only compared with the owner's scripts, never followed on its own.
		uintptr          udata;
		long             delay;    // Milliseconds it still had to wait.
	};

	// Settings and per-call state.
	bool enabled     = false;    // Read at begin().
	int  seconds     = 10;
	bool armed       = false;    // Between begin() and end().
	int  banked      = 0;        // Minutes the usecode asked for (rounded as the clock does).
	bool out_skipped = false;    // The fade to black was skipped.
	int  out_cycles  = 0;
	bool skip_in     = false;    // The fade in after the lapse is skipped.

	class Lapse : public Time_sensitive {
		bool                     active      = false;
		long                     start_total = 0;    // Clock at the start, in minutes.
		int                      minutes     = 0;
		long                     length      = 0;    // Milliseconds the lapse takes.
		long                     elapsed     = 0;
		unsigned long            last        = 0;
		bool                     hurrying    = false;
		double                   hurry_from  = 0.0;
		long                     hurry_since = 0;
		std::vector<Held_script> held;

		void hold_scripts(Game_object* obj, Time_queue* tq, uint32 now) {
			if (!obj) {
				return;
			}
			for (Usecode_script* each = Usecode_script::find(obj); each; each = Usecode_script::find(obj, each)) {
				const long delay = tq->find_delay(each, now);
				if (delay < 0) {
					continue;    // Not waiting in the queue.
				}
				uintptr             udata = 0;
				Time_sensitive*     who   = nullptr;
				Time_queue_iterator iter(tq, each);
				iter(who, udata);
				tq->remove(each);
				held.push_back({obj->weak_from_this(), each, udata, delay});
			}
		}

		void release_scripts(Time_queue* tq, uint32 now) {
			for (const Held_script& hs : held) {
				const Game_object_shared owner = hs.owner.lock();
				if (!owner) {
					continue;
				}
				// The script may have been deleted meanwhile: only re-queue it if the owner still has it.
				for (Usecode_script* each = Usecode_script::find(owner.get()); each;
					 each                 = Usecode_script::find(owner.get(), each)) {
					if (each == hs.script) {
						if (!tq->find(each)) {
							tq->add(now + hs.delay, each, hs.udata);
						}
						break;
					}
				}
			}
			held.clear();
		}

	public:
		bool is_active() const {
			return active && in_queue();
		}

		// Clean up after a lapse whose queue entry was cleared with the world (a game was loaded).
		void forget() {
			if (active && !in_queue()) {
				active = false;
				held.clear();
			}
		}

		void start(Game_object* bed, int mins, int secs) {
			Game_window* gwin = Game_window::get_instance();
			Time_queue*  tq   = gwin->get_tqueue();
			const uint32 now  = Game::get_ticks();
			active            = true;
			minutes           = mins;
			start_total       = static_cast<long>(gwin->get_clock()->get_total_minutes());
			length            = Sleep_time_core::Lapse_ms(minutes, secs);
			elapsed           = 0;
			last              = now;
			hurrying          = false;
			held.clear();
			// The clock and every NPC but the party stand still, so no schedule runs and nobody attacks.
			gwin->set_time_stopped(-1);
			hold_scripts(bed, tq, now);
			hold_scripts(gwin->get_main_actor(), tq, now);
			Party_manager* party = gwin->get_party_man();
			for (int i = 0; i < party->get_count(); ++i) {
				hold_scripts(gwin->get_npc(party->get_member(i)), tq, now);
			}
			tq->add(now, this);
		}

		void hurry() {
			if (!active || hurrying || elapsed < hurry_grace) {
				return;
			}
			hurrying    = true;
			hurry_from  = Sleep_time_core::Ease(static_cast<double>(elapsed) / static_cast<double>(length));
			hurry_since = 0;
		}

		void handle_event(unsigned long curtime, uintptr) override {
			if (!active) {
				return;
			}
			Game_window* gwin = Game_window::get_instance();
			const long   dt   = std::min(static_cast<long>(curtime - last), max_step_ms);
			last              = curtime;
			double ease;
			bool   done;
			if (hurrying) {
				hurry_since += dt;
				ease = Sleep_time_core::Hurry_ease(hurry_from, hurry_since, hurry_ms);
				done = hurry_since >= hurry_ms;
			} else {
				elapsed += dt;
				ease = Sleep_time_core::Ease(static_cast<double>(elapsed) / static_cast<double>(length));
				done = elapsed >= length;
			}
			const Main_actor* avatar = gwin->get_main_actor();
			if (done || (avatar && !avatar->get_flag(Obj_flags::asleep))) {    // Done, or woken early.
				finish();
				return;
			}
			int hour   = 0;
			int minute = 0;
			int ticks  = 0;
			Sleep_time_core::View_time(start_total, minutes, ease, hour, minute, ticks);
			gwin->get_clock()->preview_time(hour, minute, ticks);
			gwin->set_all_dirty();
			gwin->get_tqueue()->add(curtime + step_ms, this);
		}

		void finish() {
			Game_window* gwin = Game_window::get_instance();
			Time_queue*  tq   = gwin->get_tqueue();
			active            = false;
			tq->remove(this);
			gwin->get_clock()->end_preview();
			gwin->set_time_stopped(0);
			// The one stock call: the world sees the same jump it always does.
			gwin->get_clock()->increment(minutes);
			release_scripts(tq, Game::get_ticks());
			gwin->set_all_dirty();
		}
	};

	Lapse lapse;
}    // namespace

namespace Sleep_time {

	void begin() {
		lapse.forget();
		if (lapse.is_active() || armed) {
			return;
		}
		std::string yes;
		config->value("config/gameplay/sleep_time/enabled", yes, "no");
		enabled = yes == "yes";
		if (!enabled) {
			return;
		}
		config->value("config/gameplay/sleep_time/seconds", seconds, 10);
		seconds     = Sleep_time_core::Clamp_seconds(seconds);
		armed       = true;
		banked      = 0;
		out_skipped = false;
		skip_in     = false;
	}

	void end(Game_object* bed) {
		if (!armed) {
			return;
		}
		armed = false;
		if (banked <= 0) {
			// Nothing to show: leave the stock path as it was, with the fade it would have had.
			if (out_skipped) {
				Game_window::get_instance()->get_pal()->fade(out_cycles, 0);
			}
			out_skipped = false;
			return;
		}
		skip_in = out_skipped;
		lapse.start(bed, banked, seconds);
		banked      = 0;
		out_skipped = false;
	}

	bool take_fade(int cycles, int inout) {
		if (inout == 0) {
			if (!armed) {
				return false;
			}
			out_skipped = true;
			out_cycles  = cycles;
			return true;
		}
		if (skip_in) {
			skip_in = false;
			return true;
		}
		return false;
	}

	bool take_advance(int mins) {
		if (!armed) {
			return false;
		}
		banked += Sleep_time_core::Round_minutes(mins);
		return true;
	}

	bool running() {
		lapse.forget();
		return lapse.is_active();
	}

	void hurry() {
		lapse.hurry();
	}

}    // namespace Sleep_time
