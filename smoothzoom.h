/*
 *  smoothzoom.h - Smooth camera zoom: closer in towns, further out in the wilderness.
 *
 *  Copyright (C) 2025  The Exult Team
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
#ifndef SMOOTHZOOM_H
#define SMOOTHZOOM_H

#include "common_types.h"
#include "smoothzoom_core.h"

/*
 *  Smooth camera zoom. Where the mod's <PATCH>/zoom_regions.txt (smoothzoom_core.h) puts the
 *  Avatar in an "in" or "out" region, the view eases to that level: the game area shrinks or
 *  grows (as the Video options' game area does), and the change is shown as a crop of the
 *  picture that eases from one area to the other, so there is no jump. Combat, conversation,
 *  open gumps and the map editor hold the current level. Off unless config/video/smooth_zoom
 *  is yes and the data file has a region; with either missing, nothing changes and the output
 *  equals stock. Works with the Fill, Fit and Aspect Correct Fit fill modes (a centred mode
 *  keeps its pixel size, so it is left alone).
 *
 *  Work: a look at the Avatar's tile every 250 ms (no per-frame look-up of the data); per frame
 *  only while easing (a few multiplications, then the renderer draws the crop).
 */
class Smooth_zoom {
public:
	static Smooth_zoom& get();
	// Once per main-loop pass.
	void tick(uint32 now);
	// Read the option and the data file again (the Options window calls this); a zoomed view goes
	// back to the video settings' game area.
	static void refresh_config();

	bool active() const {
		return state == State::on;
	}

	// The level the view is at or easing to (smoothzoom_core.h levels), and whether it is easing.
	int level() const {
		return want_level;
	}

	bool easing() const {
		return ease_ms > 0;
	}

private:
	enum class State {
		unknown,
		off,
		on
	};

	State                  state = State::unknown;
	Smooth_zoom_core::Data data;
	uint32                 next_look = 0;
	// The game area of the video settings, and the area last set here.
	int base_w = 0, base_h = 0;
	int set_w = 0, set_h = 0;
	// The level and factor of the game area now, and the level wanted.
	int   cur_level  = Smooth_zoom_core::level_normal;
	float cur_factor = 1.0f;
	int   want_level = Smooth_zoom_core::level_normal;
	// The change under way: factors, start, length, and for a step out the top left tile of the
	// smaller view it started from.
	float  from_factor = 1.0f, to_factor = 1.0f;
	uint32 ease_start = 0;
	int    ease_ms    = 0;
	int    from_tx = 0, from_ty = 0;

	void init();
	bool can_zoom() const;
	bool held() const;
	void start(int level, uint32 now);
	void step(uint32 now);
	void finish();
	void restore_base();
	void set_area(int w, int h);
};

#endif
