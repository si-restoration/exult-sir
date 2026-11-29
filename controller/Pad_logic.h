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
 *  Foundation, Inc., 59 Temple Place - Suite 330, Boston, MA 02111-1307, USA.
 */
#ifndef PAD_LOGIC_H
#define PAD_LOGIC_H
#include <cstddef>
#include <string>
#include <vector>

/*
 *  The arithmetic of gamepad play, with no SDL and no game state (so a
 *  later version can run it on another core, and Controller_map_test.cc can
 *  test it): stick shaping, cursor steps, target order, snap choice, radial
 *  choice and trigger edges.
 */
namespace Pad_logic {
	// A stick reading in -1..1 with a round dead zone: inside it the result
	// is (0, 0); outside, the length runs 0..1 over the rest of the range
	// and the direction is kept.
	struct Stick {
		float x = 0;
		float y = 0;
	};

	Stick shape_stick(float x, float y, float dead_zone);
	// A raw SDL axis value (-32768..32767) as -1..1.
	float axis_to_float(int value);

	// Cursor movement for one frame: pixels in x and y for a shaped stick,
	// a top speed (pixels per second) and the frame time. The speed grows
	// with the square of the stick length so small pushes aim finely.
	struct Step {
		float dx = 0;
		float dy = 0;
	};

	Step cursor_step(Stick s, float pixels_per_second, unsigned frame_ms);

	// Adds a step to a position, carrying the fraction between frames, and
	// keeps the result inside 0..max_x-1, 0..max_y-1.
	struct Cursor {
		float x = 0;
		float y = 0;
	};

	Cursor move_cursor(Cursor c, Step s, int max_x, int max_y);

	// Combat targets.
	struct Target {
		long id   = 0;
		long dist = 0;    // Squared distance from the avatar, in tiles.
	};

	// Nearest first; equal distances by id, so the order never flickers.
	std::vector<long> order_targets(std::vector<Target> targets);
	// The target after current in an ordered list, wrapping around. If
	// current is not in the list the nearest one. -1 for an empty list.
	long next_target(const std::vector<long>& ordered, long current);

	// Cursor snap: pick the point best in the direction of the stick.
	struct Point {
		int x = 0;
		int y = 0;
	};

	// Returns the index of the nearest point inside a 50-degree cone around
	// (dirx, diry), or -1. Points closer than min_dist pixels to the cursor
	// (the one it is already on) are skipped.
	int pick_snap(Point from, float dirx, float diry, const std::vector<Point>& points, int min_dist = 3);
	// Radial menu: which of count entries a shaped stick points at. Entry 0
	// is straight up and they run clockwise. -1 if the stick is inside the
	// middle (shorter than min_length, 0..1).
	int pick_radial(Stick s, int count, float min_length = 0.5F);
	// A trigger as a button: pressed above on_level, released below
	// off_level (both 0..1). Returns the new state.
	bool trigger_state(bool was_down, float value, float on_level = 0.55F, float off_level = 0.35F);

	// ---- Windows (part 2) ----
	// What a pad button does inside a themed window. The names are the
	// ones used in the "window" and "conversation" lines of the map.
	enum class Win_action : unsigned char {
		none,
		up,
		down,
		left,
		right,
		confirm,
		back,
		tab_prev,
		tab_next,
		page_up,
		page_down,
		scroll_up,
		scroll_down,
		secondary,
		tertiary
	};
	// "FOCUS_UP", "CONFIRM"... (upper case); none for an unknown name.
	Win_action  win_action_from_name(const std::string& name);
	const char* win_action_name(Win_action a);
	enum class Dir : unsigned char {
		up,
		down,
		left,
		right
	};

	struct Rect {
		int x = 0;
		int y = 0;
		int w = 0;
		int h = 0;
	};

	// Directional focus: the index of the rectangle to move to from
	// rects[current] in a direction, or -1 to stay (no wrap). Candidates
	// must lie past the current one in that direction; the lowest of
	// (gap along the direction) + 2 * (offset across it) wins, and a
	// candidate that overlaps the current one's span across it gets the
	// offset taken off. Ties go to the lower index.
	int focus_dir(const std::vector<Rect>& rects, int current, Dir dir);
	// A stick as a direction with hysteresis: on at 0.55 along the dominant
	// axis, held until it falls below 0.35. was_dir: the direction held now
	// (valid only if was_held). Returns true and sets out if a direction is
	// held.
	bool stick_dir(Stick s, bool was_held, Dir was_dir, Dir& out);
	// Key repeat for a held direction: the first repeat after first_ms,
	// then one every next_ms.
	constexpr unsigned repeat_first_ms = 400;
	constexpr unsigned repeat_next_ms  = 120;

	struct Repeat {
		bool     held    = false;
		unsigned next_at = 0;
		// Call once per pass. now: milliseconds. Returns true when a
		// repeat is due. A press (held false to true) is handled by the
		// caller, which calls start().
		bool step(bool is_held, unsigned now);
		void start(unsigned now);
	};

	// A default save name: "avatar YYYY-MM-DD HH:MM" cut to max-1 bytes
	// (the date kept; the avatar name is shortened first).
	std::string save_name(const std::string& avatar, int year, int month, int day, int hour, int minute, std::size_t max);
}    // namespace Pad_logic
#endif
