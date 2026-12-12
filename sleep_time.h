/**
 ** sleep_time.h - Sleep with time passing: the night goes by in view.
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

#ifndef INCL_SLEEP_TIME_H
#define INCL_SLEEP_TIME_H 1

class Game_object;

// While config/gameplay/sleep_time/enabled is yes, the sleep usecode's black
// fade and clock jump become a short view of the night passing.  The world sees
// exactly what the stock jump does: the clock and the other NPCs stand still
// while the screen shows the hours go by, then the stock increment runs once.
// With the option off, or nothing banked, none of this does anything.
namespace Sleep_time {
	// Around the call of the sleep usecode in Sleep_schedule::now_what.
	void begin();
	void end(Game_object* bed);
	// The fade_palette_sleep intrinsic: true if this palette fade is skipped.
	bool take_fade(int cycles, int inout);
	// The advance_time intrinsic: true if the minutes were banked for the lapse.
	bool take_advance(int minutes);
	// A lapse is on screen.
	bool running();
	// Finish the lapse quickly.
	void hurry();
}    // namespace Sleep_time

#endif
