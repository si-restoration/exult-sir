/*
 * Copyright (C) 2015  Chaoji Li
 * Copyright (C) 2015-2022  The Exult Team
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

#include "touchui.h"

#include "exult.h"
#include "gamewin.h"

#include <cstdlib>
#include <cstring>
#include <iostream>
#include <limits>
#include <string>

uint32 TouchUI::eventType = std::numeric_limits<uint32>::max();

void TouchUI::onTextInput(const char* text) {
	if (text == nullptr) {
		return;
	}

	SDL_Event event;
	SDL_zero(event);
	event.type       = TouchUI::eventType;
	event.user.code  = TouchUI::EVENT_CODE_TEXT_INPUT;
	event.user.data1 = strdup(text);
	event.user.data2 = nullptr;
	SDL_PushEvent(&event);
}

void TouchUI::startTextInput(SDL_Window* window) {
	SDL_PropertiesID props = SDL_CreateProperties();
	SDL_SetBooleanProperty(props, SDL_PROP_TEXTINPUT_AUTOCORRECT_BOOLEAN, false);
	SDL_SetNumberProperty(props, SDL_PROP_TEXTINPUT_CAPITALIZATION_NUMBER, SDL_CAPITALIZE_NONE);
	SDL_StartTextInputWithProperties(window, props);
	SDL_DestroyProperties(props);
}

void TouchUI::setTextInputArea(SDL_Window* window, int gx1, int gy1, int gx2, int gy2) {
	Game_window* gwin = Game_window::get_instance();
	int          sx1, sy1, sx2, sy2;
	gwin->get_win()->game_to_screen(gx1, gy1, false, sx1, sy1);
	gwin->get_win()->game_to_screen(gx2, gy2, false, sx2, sy2);
	SDL_Renderer* renderer = SDL_GetRenderer(window);
	float         wx1, wy1, wx2, wy2;
	SDL_RenderCoordinatesToWindow(renderer, sx1, sy1, &wx1, &wy1);
	SDL_RenderCoordinatesToWindow(renderer, sx2, sy2, &wx2, &wy2);
	SDL_Rect windowRect = {static_cast<int>(wx1), static_cast<int>(wy1), static_cast<int>(wx2 - wx1), static_cast<int>(wy2 - wy1)};
	SDL_SetTextInputArea(window, &windowRect, 0);
}

TouchUI::TouchUI() {
	TouchUI::eventType = SDL_RegisterEvents(1);
}

/*
 *  One owner of text input at a time. See touchui.h.
 */
namespace TextInput {
	namespace {
		struct State {
			const void* owner      = nullptr;
			SDL_Window* window     = nullptr;
			const char* who        = "";
			Stats       stats      = {};
			unsigned    pumps      = 0;    // Event pumps seen (roughly)
			unsigned    start_pump = 0;    // pumps when the holder started
			bool        watching   = false;
		};

		State st;

		bool tracing() {
			static const bool on = [] {
				const char* e = std::getenv("EXULT_TEXTINPUT_TRACE");
				return e != nullptr && *e != '\0' && *e != '0';
			}();
			return on;
		}

		void trace(const char* what, const char* who, const char* extra = nullptr) {
			if (tracing()) {
				std::cerr << "TEXTINPUT " << what << " " << who;
				if (extra != nullptr) {
					std::cerr << " " << extra;
				}
				std::cerr << " (" << st.stats.starts << " starts, " << st.stats.stops << " stops)\n";
			}
		}

		void set_area(SDL_Window* window, const Area* area) {
			if (touchui != nullptr && area != nullptr) {
				TouchUI::setTextInputArea(window, area->gx1, area->gy1, area->gx2, area->gy2);
			}
		}

		bool SDLCALL on_event(void*, SDL_Event*) {
			++st.pumps;
			return true;
		}

		// Stops SDL text input on the holder's window and forgets the holder.
		void release() {
			if (st.pumps == st.start_pump) {
				// Started and stopped with no event pump between: on macOS SDL then
				// releases a field editor AppKit has not yet taken in.
				++st.stats.unpumped;
				trace("UNPUMPED", st.who, "stopped before any event pump since its start");
			}
			if (st.window != nullptr && SDL_TextInputActive(st.window)) {
				SDL_StopTextInput(st.window);
				++st.stats.stops;
			}
			st.owner  = nullptr;
			st.window = nullptr;
			st.who    = "";
		}
	}    // namespace

	void start(const void* owner, const char* who, SDL_Window* window, const Area* area) {
		if (owner == nullptr || window == nullptr) {
			return;
		}
		if (st.owner != nullptr && st.window == window) {
			if (SDL_TextInputActive(window)) {
				if (st.owner != owner) {
					// A dialog over the holder: same SDL window, input stays on.
					++st.stats.handovers;
					trace("HANDOVER", who, st.who);
					st.owner = owner;
					st.who   = who;
				}
				set_area(window, area);
				return;
			}
			++st.stats.lost;
			trace("LOST", st.who, "text input was switched off without stop(); restarting");
			st.owner  = nullptr;
			st.window = nullptr;
		}
		if (st.owner != nullptr) {
			++st.stats.takeovers;
			trace("TAKEOVER", who, st.who);
			release();
		}
		if (SDL_TextInputActive(window)) {
			++st.stats.strays;
			trace("STRAY", who, "text input was on with no owner; stopping it first");
			SDL_StopTextInput(window);
			++st.stats.stops;
		}
		if (!st.watching) {
			st.watching = SDL_AddEventWatch(on_event, nullptr);
		}
		set_area(window, area);
		if (touchui != nullptr) {
			TouchUI::startTextInput(window);
		} else {
			SDL_StartTextInput(window);
		}
		++st.stats.starts;
		st.start_pump = st.pumps;
		st.owner      = owner;
		st.window     = window;
		st.who        = who;
		trace("START", who);
	}

	void stop(const void* owner) {
		if (owner == nullptr || st.owner == nullptr) {
			return;    // Nothing held: a repeated stop is harmless.
		}
		if (st.owner != owner) {
			// Must not switch off the input of whoever holds it now (a window
			// under a dialog, for one). A no-op, not a fault.
			++st.stats.ignored;
			trace("SKIP", "stop by a caller that is not the holder", st.who);
			return;
		}
		const char* who = st.who;
		release();
		trace("STOP", who);
	}

	void pumped() {
		++st.pumps;
	}

	void stop_all(const char* who) {
		if (st.owner == nullptr) {
			return;
		}
		release();
		trace("STOP", who);
	}

	const void* owner() {
		return st.owner;
	}

	bool held_by(const void* owner) {
		return owner != nullptr && st.owner == owner;
	}

	Stats stats() {
		return st.stats;
	}

	namespace {
		// What breaks the rules now, or empty.
		std::string first_problem() {
			const unsigned held = st.owner != nullptr ? 1U : 0U;
			if (st.stats.starts != st.stats.stops + held) {
				return std::to_string(st.stats.starts) + " starts, " + std::to_string(st.stats.stops) + " stops, held "
					   + std::to_string(held);
			}
			if (st.window != nullptr && !SDL_TextInputActive(st.window)) {
				return "holder recorded but SDL text input is off";
			}
			if (st.owner == nullptr) {
				SDL_Window* w = SDL_GetKeyboardFocus();
				if (w != nullptr && SDL_TextInputActive(w)) {
					return "SDL text input is on and no owner holds it";
				}
			}
			if (st.stats.takeovers != 0 || st.stats.strays != 0 || st.stats.lost != 0 || st.stats.unpumped != 0) {
				return std::to_string(st.stats.takeovers) + " takeovers, " + std::to_string(st.stats.strays) + " strays, "
					   + std::to_string(st.stats.lost) + " lost, " + std::to_string(st.stats.unpumped) + " unpumped";
			}
			return {};
		}
	}    // namespace

	bool balanced(std::string* why) {
		const std::string problem = first_problem();
		if (why != nullptr) {
			*why = problem;
		}
		return problem.empty();
	}
}    // namespace TextInput
