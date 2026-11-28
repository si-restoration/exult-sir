/*
 * Copyright (C) 2015  Chaoji Li
 * Copyright (C) 2015-2025  The Exult Team
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Library General Public
 * License as published by the Free Software Foundation; either
 * version 2 of the License, or (at your option) any later version.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Library General Public License for more details.
 *
 * You should have received a copy of the GNU Library General Public
 * License along with this library; if not, write to the
 * Free Software Foundation, Inc., 59 Temple Place - Suite 330,
 * Boston, MA  02111-1307, USA.
 */

#ifndef TOUCHUI_H
#define TOUCHUI_H

#ifdef __GNUC__
#	pragma GCC diagnostic push
#	pragma GCC diagnostic ignored "-Wold-style-cast"
#	pragma GCC diagnostic ignored "-Wzero-as-null-pointer-constant"
#	if !defined(__llvm__) && !defined(__clang__)
#		pragma GCC diagnostic ignored "-Wuseless-cast"
#	endif
#endif    // __GNUC__
#include <SDL3/SDL.h>
#ifdef __GNUC__
#	pragma GCC diagnostic pop
#endif    // __GNUC__

#include "common_types.h"

#include <string>

/*
 *  Text input (the IME field editor on macOS, the on-screen keyboard on touch
 *  screens) has one owner at a time, and SDL_StartTextInput is never called
 *  twice without SDL_StopTextInput in between. Callers pass themselves as the
 *  owner. A start by a second owner on the same SDL window hands input over
 *  without SDL calls (a dialog opened over a window); the owner then changes.
 *  stop() is a no-op (SKIP) unless the caller holds input. An owner must stop before
 *  it is destroyed. EXULT_TEXTINPUT_TRACE=1 logs every start, stop and
 *  handover and skipped stop to stderr, and every rule break (TAKEOVER,
 *  STRAY, LOST, UNPUMPED).
 */
namespace TextInput {
	struct Stats {
		unsigned starts;       // SDL_StartTextInput calls made
		unsigned stops;        // SDL_StopTextInput calls made
		unsigned handovers;    // Input passed to another owner on the same window
		unsigned takeovers;    // A start while another owner held input on another window (stopped first)
		unsigned strays;       // A start while SDL had text input on that no owner held (stopped first)
		unsigned lost;         // The owner's input was found switched off behind its back
		unsigned ignored;      // stop() while another owner held input (a no-op)
		unsigned unpumped;     // A stop with no event pump since the start (see pumped())
	};

	struct Area {
		int gx1, gy1, gx2, gy2;    // Game coordinates
	};

	// Gives `owner` text input on `window`. A touch UI also gets the input area.
	void start(const void* owner, const char* who, SDL_Window* window, const Area* area = nullptr);
	// Stops text input if `owner` holds it.
	void stop(const void* owner);
	// A modal loop has pumped events (Mui_window::run() calls it; an SDL event watch counts too).
	void pumped();
	// Stops text input whoever holds it (the window on top wants none).
	void        stop_all(const char* who);
	const void* owner();
	bool        held_by(const void* owner);
	Stats       stats();
	// True when SDL's text input state agrees with the owner record, every start has a stop
	// and no rule was broken.
	bool balanced(std::string* why = nullptr);
}    // namespace TextInput

class TouchUI {
public:
	static uint32 eventType;

	enum {
		EVENT_CODE_INVALID    = 0,
		EVENT_CODE_TEXT_INPUT = 1
	};

	static void onTextInput(const char* text);
	static void startTextInput(SDL_Window* window);
	static void setTextInputArea(SDL_Window* window, int gx1, int gy1, int gx2, int gy2);

	TouchUI();
	virtual ~TouchUI()                   = default;
	virtual void showGameControls()      = 0;
	virtual void hideGameControls()      = 0;
	virtual void showButtonControls()    = 0;
	virtual void hideButtonControls()    = 0;
	virtual void showPauseControls()     = 0;
	virtual void hidePauseControls()     = 0;
	virtual void onDpadLocationChanged() = 0;
};

#endif
