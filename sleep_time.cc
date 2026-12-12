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
#include "effects.h"
#include "egg.h"
#include "game.h"
#include "gameclk.h"
#include "gamewin.h"
#include "party.h"
#include "sleep_time_core.h"
#include "tqueue.h"
#include "ucmachine.h"
#include "ucsched.h"

#include <algorithm>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

#ifdef __APPLE__
#	include <TargetConditionals.h>
#endif
#if (defined(__linux__) && !defined(__ANDROID__)) || (defined(__APPLE__) && !TARGET_OS_IPHONE)
#	define SLEEP_TIME_GATE 1
#	include <sys/wait.h>
#	include <unistd.h>
#endif

static_assert(Sleep_time_core::ticks_per_minute == ticks_per_minute, "sleep_time_core must use the game's ticks per minute");

namespace {
	constexpr long step_ms     = 20;      // Time between palette updates.
	constexpr long max_step_ms = 100;     // Longest time one step may count (a stall must not skip the lapse).
	constexpr long hurry_grace = 1000;    // A click this soon is probably the one that ended "Pleasant dreams".
	constexpr long hurry_ms    = 800;     // How long a hurried lapse takes to finish.

	// A script that was queued by the sleep usecode (the wake-up), put back after the lapse.
	struct Held_script {
		Game_object_weak owner;
		Usecode_script*  script;    // Only compared with the owner's scripts, never followed on its own.
		uintptr          udata;
		long             delay;    // Milliseconds it still had to wait.
	};

	// Settings and per-call state.
	int  seconds     = 10;       // Read at begin().
	bool armed       = false;    // Between begin() and end().
	long start_clock = 0;        // The clock at begin(), in minutes.
	bool out_skipped = false;    // The fade to black was skipped.
	int  out_cycles  = 0;
	bool skip_in     = false;    // The fade in after the lapse is skipped.

	// The equivalence gate (EXULT_SLEEP_TIME_GATE=<file prefix>, headless test runs only): at begin() the
	// process forks. The child takes the stock path and writes <prefix>.stock right after the sleep usecode;
	// the parent shows the lapse and writes <prefix>.lapse when it ends, before anything else runs. Both come
	// from one state, random numbers included, so the two files must be equal.
	std::string gate_prefix;
	bool        gate_child = false;
	long        gate_pid   = 0;

	void Write_state(const std::string& path) {
		Game_window*  gwin = Game_window::get_instance();
		std::ofstream out(path);
		if (!out) {
			return;
		}
		const Game_clock* clock = gwin->get_clock();
		out << "clock " << clock->get_day() << ' ' << clock->get_hour() << ':' << clock->get_minute() << ' ' << clock->get_ticks()
			<< '\n';
		out << "weather " << gwin->get_effects()->get_weather() << '\n';
		Party_manager* party = gwin->get_party_man();
		out << "party";
		for (int i = 0; i < party->get_count(); ++i) {
			out << ' ' << party->get_member(i);
		}
		out << '\n';
		for (int n = 0; n < gwin->get_num_npcs(); ++n) {
			const Actor* npc = gwin->get_npc(n);
			if (!npc || npc->is_unused()) {
				continue;
			}
			const Tile_coord t = npc->get_tile();
			out << "npc " << n << " shape " << npc->get_shapenum() << " frame " << npc->get_framenum() << " at " << t.tx << ','
				<< t.ty << ',' << t.tz << " sched " << npc->get_schedule_type() << " align " << npc->get_alignment() << " flags";
			for (int f = 0; f < 64; ++f) {
				if (npc->get_flag(f)) {
					out << ' ' << f;
				}
			}
			out << " props";
			for (int p = 0; p <= Actor::food_level; ++p) {
				out << ' ' << npc->get_property(p);
			}
			out << '\n';
		}
		const Main_actor* avatar = gwin->get_main_actor();
		if (avatar) {
			Egg_vector eggs;
			avatar->find_nearby_eggs(eggs, c_any_shapenum, 64);
			std::vector<std::string> lines;
			for (const Egg_object* egg : eggs) {
				const Tile_coord t = egg->get_tile();
				lines.push_back(
						"egg " + std::to_string(t.tx) + ',' + std::to_string(t.ty) + ',' + std::to_string(t.tz) + " type "
						+ std::to_string(egg->get_type()) + " criteria " + std::to_string(egg->get_criteria()) + " hatched "
						+ std::to_string(egg->is_hatched() ? 1 : 0));
			}
			std::sort(lines.begin(), lines.end());
			for (const std::string& line : lines) {
				out << line << '\n';
			}
		}
		Usecode_machine* uc = gwin->get_usecode();
		out << "gflags";
		for (int i = 0; i < static_cast<int>(Usecode_machine::max_num_gflags); ++i) {
			if (uc->get_global_flag_bool(i)) {
				out << ' ' << i;
			}
		}
		out << '\n';
		out << "scripts " << Usecode_script::get_count() << '\n';
	}

	// The lapse: the whole time queue is paused (the clock, every NPC and the party, eggs, weather and every
	// script stand still), and only this entry, marked 'always', runs to show the palette of the passing hours.
	class Lapse : public Time_sensitive {
		bool                     active = false;
		bool                     paused = false;    // The queue is paused (from the first event on).
		Game_object_weak         bed;
		long                     start_total = 0;    // Clock at the start, in minutes.
		int                      minutes     = 0;
		long                     length      = 0;    // Milliseconds the lapse takes.
		long                     elapsed     = 0;
		unsigned long            last        = 0;
		bool                     hurrying    = false;
		double                   hurry_from  = 0.0;
		long                     hurry_since = 0;
		std::vector<Held_script> held;
		uint32                   started         = 0;    // For the gate's log only.
		bool                     asleep_at_start = false;

		// Take the object's queued scripts off the queue with what they have left to wait; a paused queue would
		// otherwise run them at once on resume, instead of their delay after the clock moved.
		void hold_scripts(Game_object* obj, Time_queue* tq, uint32 now) {
			if (!obj) {
				return;
			}
			for (Usecode_script* each = Usecode_script::find(obj); each; each = Usecode_script::find(obj, each)) {
				const long delay = tq->find_delay(each, now);
				if (delay < 0) {
					continue;    // Not waiting in the queue.
				}
				Time_sensitive*     who   = nullptr;
				uintptr             udata = 0;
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
				// Only re-queue it if the owner still has it (it was not deleted meanwhile).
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
		Lapse() {
			set_always(true);    // Runs while the queue is paused.
		}

		bool is_active() const {
			return active;
		}

		// After the world was cleared (a game was loaded): the queue no longer holds this entry.
		void forget() {
			if (active && !in_queue()) {
				active = false;
				held.clear();
				Game_window* gwin = Game_window::get_instance();
				gwin->get_clock()->end_preview();
				if (paused) {
					gwin->get_tqueue()->resume(Game::get_ticks());
				}
				paused = false;
			}
		}

		// Called right after the sleep usecode. The queue pass that ran it goes on as in stock; the lapse pauses
		// the queue at its first event, queued at 'when' (the time the sleep began, so the gate's two processes
		// queue it at the same place).
		void start(Game_object* bedobj, long from, int mins, int secs, uint32 when) {
			Game_window* gwin = Game_window::get_instance();
			active            = true;
			paused            = false;
			bed               = bedobj ? bedobj->weak_from_this() : Game_object_weak();
			minutes           = mins;
			start_total       = from;
			length            = Sleep_time_core::Lapse_ms(minutes, secs);
			elapsed           = 0;
			hurrying          = false;
			held.clear();
			gwin->get_tqueue()->add(when, this);
			// The usecode's clock jump set the new hour's palette; show the start of the night until the first step.
			int hour   = 0;
			int minute = 0;
			int ticks  = 0;
			Sleep_time_core::View_time(start_total, minutes, 0.0, hour, minute, ticks);
			gwin->get_clock()->preview_time(hour, minute, ticks);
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
			if (!paused) {
				// From here on the clock, every NPC and the party, eggs, weather and every script stand still.
				Time_queue* tq = gwin->get_tqueue();
				tq->pause(curtime);
				paused                          = true;
				last                            = curtime;
				started                         = Game::get_ticks();
				asleep_at_start                 = gwin->get_main_actor() && gwin->get_main_actor()->get_flag(Obj_flags::asleep);
				const Game_object_shared bedobj = bed.lock();
				hold_scripts(bedobj.get(), tq, curtime);
				hold_scripts(gwin->get_main_actor(), tq, curtime);
				Party_manager* party = gwin->get_party_man();
				for (int i = 0; i < party->get_count(); ++i) {
					hold_scripts(gwin->get_npc(party->get_member(i)), tq, curtime);
				}
				tq->add(curtime + step_ms, this);
				return;
			}
			const long dt = std::min(static_cast<long>(curtime - last), max_step_ms);
			last          = curtime;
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
			if (done) {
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
			paused            = false;
			tq->remove(this);
			gwin->get_clock()->end_preview();
			tq->resume(Game::get_ticks());
			release_scripts(tq, Game::get_ticks());
			gwin->set_all_dirty();
#ifdef SLEEP_TIME_GATE
			if (!gate_prefix.empty()) {
				std::cerr << "SLEEP_TIME: lapse of " << minutes << " minutes took " << (Game::get_ticks() - started)
						  << " ms (length " << length << " ms, hurried " << (hurrying ? 1 : 0) << ", Avatar asleep at the start "
						  << (asleep_at_start ? 1 : 0) << ")" << std::endl;
				Write_state(gate_prefix + ".lapse");
				if (gate_pid > 0) {
					int status = 0;
					waitpid(static_cast<pid_t>(gate_pid), &status, 0);
					gate_pid = 0;
				}
			}
#endif
		}
	};

	Lapse lapse;

	uint32 begin_ticks = 0;    // When the sleep began.

#ifdef SLEEP_TIME_GATE
	// The gate's child writes its state at the same place in the queue as the parent's lapse pauses it.
	class Gate_dump : public Time_sensitive {
	public:
		Gate_dump() {
			set_always(true);
		}

		void handle_event(unsigned long, uintptr) override {
			Write_state(gate_prefix + ".stock");
			_exit(0);
		}
	};

	Gate_dump gate_dump;
#endif
}    // namespace

namespace Sleep_time {

	void begin() {
		lapse.forget();
		if (lapse.is_active() || armed) {
			return;
		}
		std::string yes;
		config->value("config/gameplay/sleep_time/enabled", yes, "no");
		if (yes != "yes") {
			return;
		}
		config->value("config/gameplay/sleep_time/seconds", seconds, 10);
		seconds     = Sleep_time_core::Clamp_seconds(seconds);
		armed       = true;
		start_clock = static_cast<long>(Game_window::get_instance()->get_clock()->get_total_minutes());
		begin_ticks = Game::get_ticks();
		out_skipped = false;
		skip_in     = false;
#ifdef SLEEP_TIME_GATE
		const char* gate = std::getenv("EXULT_SLEEP_TIME_GATE");
		gate_prefix      = gate ? gate : "";
		if (!gate_prefix.empty()) {
			const pid_t pid = fork();
			if (pid == 0) {
				gate_child = true;
				armed      = false;    // The child takes the stock path.
			} else if (pid > 0) {
				gate_pid = pid;
			}
		}
#endif
	}

	void end(Game_object* bed) {
#ifdef SLEEP_TIME_GATE
		if (gate_child) {
			gate_child = false;
			Game_window::get_instance()->get_tqueue()->add(begin_ticks, &gate_dump);
			return;
		}
#endif
		if (!armed) {
			return;
		}
		armed           = false;
		const long now  = static_cast<long>(Game_window::get_instance()->get_clock()->get_total_minutes());
		const long mins = now - start_clock;
		if (mins <= 0) {
			// Nothing to show: leave the screen as the stock path would have, with the fade it asked for.
			if (out_skipped) {
				Game_window::get_instance()->get_pal()->fade(out_cycles, 0);
			}
			out_skipped = false;
			return;
		}
		skip_in = out_skipped;
		lapse.start(bed, start_clock, static_cast<int>(mins), seconds, begin_ticks);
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

	bool running() {
		lapse.forget();
		return lapse.is_active();
	}

	void hurry() {
		lapse.hurry();
	}

}    // namespace Sleep_time
