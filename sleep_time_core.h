/**
 ** sleep_time_core.h - Sleep with time passing: the maths only.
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
#ifndef INCL_SLEEP_TIME_CORE_H
#define INCL_SLEEP_TIME_CORE_H 1

// Pure maths: no game state, no SDL.  Every input and output is explicit, so it
// can be tested alone and run on any thread.
namespace Sleep_time_core {
	// Game clock ticks in one game minute (the same value as ticks_per_minute in gameclk.h).
	constexpr int ticks_per_minute = 25;

	// Minutes the stock clock really advances for a request of 'minutes':
	// Game_clock::increment rounds to the nearest 15.
	int Round_minutes(int minutes);

	// Night length in seconds from the config value: clamped to 3-60.
	int Clamp_seconds(int seconds);

	// Milliseconds a lapse of 'minutes' lasts when a night of 8 hours lasts
	// 'seconds_per_night'.  Never shorter than 3000.
	long Lapse_ms(int minutes, int seconds_per_night);

	// Smoothstep 0..1: starts and ends slowly.  Input is clamped.
	double Ease(double t);

	// Ease for a lapse that was hurried: from 'from' (0..1, where the lapse
	// had reached) to 1 over 'hurry_ms', smoothly.
	double Hurry_ease(double from, long since_hurry_ms, long hurry_ms);

	// Ticks of a lapse of 'total_ticks' reached at eased position 'ease'.
	long Ticks_at(double ease, long total_ticks);

	// The clock a viewer sees at 'ease' through a lapse that starts at
	// 'start_total_minutes' (days * 1440 + hours * 60 + minutes) and runs
	// 'minutes' (already rounded).  At ease 1 it is the time stock ends on,
	// with ticks 0.  The day wraps past midnight.
	void View_time(long start_total_minutes, long minutes, double ease, int& hour, int& minute, int& ticks);
}    // namespace Sleep_time_core

#endif
