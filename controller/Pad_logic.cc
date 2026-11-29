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
#ifdef HAVE_CONFIG_H
#	include <config.h>
#endif
#include "Pad_logic.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstdio>

namespace Pad_logic {
	Stick shape_stick(float x, float y, float dead_zone) {
		dead_zone       = std::clamp(dead_zone, 0.0F, 0.95F);
		const float len = std::sqrt((x * x) + (y * y));
		if (len <= dead_zone || len <= 0.0F) {
			return {};
		}
		const float shaped = std::min(1.0F, (len - dead_zone) / (1.0F - dead_zone));
		return {x / len * shaped, y / len * shaped};
	}

	float axis_to_float(int value) {
		const int clamped = std::clamp(value, -32768, 32767);
		return clamped < 0 ? static_cast<float>(clamped) / 32768.0F : static_cast<float>(clamped) / 32767.0F;
	}

	Step cursor_step(Stick s, float pixels_per_second, unsigned frame_ms) {
		const float len = std::sqrt((s.x * s.x) + (s.y * s.y));
		if (len <= 0.0F || pixels_per_second <= 0.0F) {
			return {};
		}
		// Speed is quadratic in the length; the direction is the stick's.
		const float seconds = static_cast<float>(std::min(frame_ms, 100U)) / 1000.0F;
		const float dist    = pixels_per_second * len * len * seconds;
		return {s.x / len * dist, s.y / len * dist};
	}

	Cursor move_cursor(Cursor c, Step s, int max_x, int max_y) {
		c.x = std::clamp(c.x + s.dx, 0.0F, static_cast<float>(std::max(max_x - 1, 0)));
		c.y = std::clamp(c.y + s.dy, 0.0F, static_cast<float>(std::max(max_y - 1, 0)));
		return c;
	}

	std::vector<long> order_targets(std::vector<Target> targets) {
		std::sort(targets.begin(), targets.end(), [](const Target& a, const Target& b) {
			return a.dist != b.dist ? a.dist < b.dist : a.id < b.id;
		});
		std::vector<long> out;
		out.reserve(targets.size());
		for (const auto& t : targets) {
			out.push_back(t.id);
		}
		return out;
	}

	long next_target(const std::vector<long>& ordered, long current) {
		if (ordered.empty()) {
			return -1;
		}
		const auto it = std::find(ordered.begin(), ordered.end(), current);
		if (it == ordered.end()) {
			return ordered.front();
		}
		const auto nxt = it + 1;
		return nxt == ordered.end() ? ordered.front() : *nxt;
	}

	int pick_snap(Point from, float dirx, float diry, const std::vector<Point>& points, int min_dist) {
		const float dlen = std::sqrt((dirx * dirx) + (diry * diry));
		if (dlen <= 0.0F) {
			return -1;
		}
		dirx /= dlen;
		diry /= dlen;
		constexpr float cos_limit = 0.906F;    // cos(25 degrees)
		int             best      = -1;
		float           best_dist = 0;
		for (size_t i = 0; i < points.size(); i++) {
			const auto  dx   = static_cast<float>(points[i].x - from.x);
			const auto  dy   = static_cast<float>(points[i].y - from.y);
			const float dist = std::sqrt((dx * dx) + (dy * dy));
			if (dist < static_cast<float>(min_dist)) {
				continue;
			}
			if (((dx * dirx) + (dy * diry)) / dist < cos_limit) {
				continue;
			}
			if (best < 0 || dist < best_dist) {
				best      = static_cast<int>(i);
				best_dist = dist;
			}
		}
		return best;
	}

	int pick_radial(Stick s, int count, float min_length) {
		if (count <= 0) {
			return -1;
		}
		const float len = std::sqrt((s.x * s.x) + (s.y * s.y));
		if (len < min_length) {
			return -1;
		}
		// Angle clockwise from straight up (screen y grows downwards).
		constexpr float two_pi = 6.28318530718F;
		float           angle  = std::atan2(s.x, -s.y);
		if (angle < 0) {
			angle += two_pi;
		}
		const float slice = two_pi / static_cast<float>(count);
		return static_cast<int>((angle + (slice / 2)) / slice) % count;
	}

	bool trigger_state(bool was_down, float value, float on_level, float off_level) {
		if (was_down) {
			return value > off_level;
		}
		return value >= on_level;
	}

	namespace {
		const char* const win_names[] = {"",           "FOCUS_UP",  "FOCUS_DOWN", "FOCUS_LEFT", "FOCUS_RIGHT", "CONFIRM",   "BACK",
										 "TAB_PREV",   "TAB_NEXT",  "PAGE_UP",    "PAGE_DOWN",  "SCROLL_UP",   "SCROLL_DOWN",
										 "SECONDARY",  "TERTIARY"};
		constexpr int win_count = static_cast<int>(sizeof(win_names) / sizeof(win_names[0]));
	}    // namespace
	Win_action win_action_from_name(const std::string& name) {
		for (int i = 1; i < win_count; i++) {
			if (name == win_names[i]) {
				return static_cast<Win_action>(i);
			}
		}
		return Win_action::none;
	}
	const char* win_action_name(Win_action a) {
		const int i = static_cast<int>(a);
		return i >= 0 && i < win_count ? win_names[i] : "";
	}
	namespace {
		// Only rectangles beyond the current one (overlapping it little along the
		// direction, if at all) are candidates.
		int focus_pick(const std::vector<Rect>& rects, int current, Dir dir) {
			const Rect& c    = rects[size_t(current)];
			const bool  vert = dir == Dir::up || dir == Dir::down;
			int         best = -1;
			long        best_score = 0;
			for (int i = 0; i < static_cast<int>(rects.size()); i++) {
				const Rect& r = rects[size_t(i)];
				if (i == current || r.w <= 0 || r.h <= 0) {
					continue;
				}
				long gap;
				long across;
				bool overlap;
				if (vert) {
					gap          = dir == Dir::down ? r.y - (c.y + c.h) : c.y - (r.y + r.h);
					overlap      = r.x < c.x + c.w && c.x < r.x + r.w;
					across       = std::labs((r.x + r.w / 2) - (c.x + c.w / 2));
				} else {
					gap          = dir == Dir::right ? r.x - (c.x + c.w) : c.x - (r.x + r.w);
					overlap      = r.y < c.y + c.h && c.y < r.y + r.h;
					across       = std::labs((r.y + r.h / 2) - (c.y + c.h / 2));
				}
				// A little overlap along the direction is allowed (a footer
				// button that clips the last row), half the smaller of the two sizes.
				const long tol = (vert ? std::min(c.h, r.h) : std::min(c.w, r.w)) / 2;
				if (gap < -tol) {
					continue;
				}
				gap = std::max(gap, 0L);
				// A candidate sharing the span across is a straight neighbour.
				if (overlap) {
					across /= 4;
				}
				// Up and down walk a form row by row, so the nearest row wins and
				// the offset across only picks among the controls of one row. Left
				// and right move between columns, where alignment matters more.
				const long score = vert ? 8 * gap + across : gap + 2 * across;
				if (best < 0 || score < best_score) {
					best       = i;
					best_score = score;
				}
			}
			return best;
		}
	}    // namespace
	int focus_dir(const std::vector<Rect>& rects, int current, Dir dir) {
		if (current < 0 || current >= static_cast<int>(rects.size())) {
			return -1;
		}
		return focus_pick(rects, current, dir);
	}
	bool stick_dir(Stick s, bool was_held, Dir was_dir, Dir& out) {
		const float ax  = std::fabs(s.x);
		const float ay  = std::fabs(s.y);
		const float big = std::max(ax, ay);
		const float lim = was_held ? 0.35F : 0.55F;
		if (big < lim) {
			return false;
		}
		if (was_held) {
			// Keep the direction while it is still the dominant axis or
			// within the hold level.
			const bool was_vert = was_dir == Dir::up || was_dir == Dir::down;
			const float along   = was_vert ? ay : ax;
			if (along >= 0.35F && along * 1.0F >= (was_vert ? ax : ay) * 0.7F) {
				out = was_dir;
				return true;
			}
		}
		if (ax > ay) {
			out = s.x < 0 ? Dir::left : Dir::right;
		} else {
			out = s.y < 0 ? Dir::up : Dir::down;
		}
		return true;
	}
	void Repeat::start(unsigned now) {
		held    = true;
		next_at = now + repeat_first_ms;
	}
	bool Repeat::step(bool is_held, unsigned now) {
		if (!is_held) {
			held = false;
			return false;
		}
		if (!held) {
			start(now);
			return false;
		}
		if (static_cast<int>(now - next_at) >= 0) {
			next_at = now + repeat_next_ms;
			return true;
		}
		return false;
	}
	std::string save_name(const std::string& avatar, int year, int month, int day, int hour, int minute, std::size_t max) {
		char stamp[32];
		std::snprintf(stamp, sizeof(stamp), "%04d-%02d-%02d %02d:%02d", year, month, day, hour, minute);
		const std::string when = stamp;
		if (max == 0) {
			return {};
		}
		const std::size_t room = max - 1;
		if (when.size() >= room) {
			return when.substr(0, room);
		}
		std::string name = avatar;
		const std::size_t sep = name.empty() ? 0 : 1;
		if (name.size() + sep + when.size() > room) {
			name.resize(room - sep - when.size());
		}
		while (!name.empty() && name.back() == ' ') {
			name.pop_back();
		}
		return name.empty() ? when : name + " " + when;
	}
}    // namespace Pad_logic
