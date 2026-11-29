/*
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
 */

#ifdef HAVE_CONFIG_H
#	include <config.h>
#endif

#include "weatherdrops.h"

#include <algorithm>
#include <cmath>

namespace Weather_drops {

	namespace {
		constexpr int splash_ages = 3;
		// 8 * sin(2 pi i / 16): the snow's sideways sway.
		constexpr int sway_table[16] = {0, 3, 6, 7, 8, 7, 6, 3, 0, -3, -6, -7, -8, -7, -6, -3};

		int step_x16_rain(const Settings& set) {
			return 16 * stock_rain_step * set.wind / 100;
		}

		int step_y16_rain(const Settings& set) {
			return 16 * stock_rain_step * set.speed / 100;
		}

		int amplitude(Size s) {
			return s == Size::large ? 2 : (s == Size::larger ? 1 : 0);
		}

		int rain_tail(const Settings& set) {
			const double sx  = step_x16_rain(set) / 16.0;
			const double sy  = step_y16_rain(set) / 16.0;
			const double len = std::sqrt(sx * sx + sy * sy);
			const double f   = set.size == Size::large ? 1.0 : 0.6;
			return std::clamp(static_cast<int>(std::lround(len * f)), 3, 14);
		}

		void add(Stamp* out, int& n, int dx, int dy, int frame) {
			if (n < max_stamps) {
				out[n++] = Stamp{dx, dy, frame};
			}
		}
	}    // namespace

	int Field::step_x16(Kind kind, const Settings& set) {
		return kind == Kind::rain ? step_x16_rain(set) : (16 * stock_snow_step * set.wind / 100) * set.speed / 100;
	}

	int Field::step_y16(Kind kind, const Settings& set) {
		return kind == Kind::rain ? step_y16_rain(set) : 16 * stock_snow_step * set.speed / 100;
	}

	int Field::reach(Kind kind, const Settings& set) {
		if (kind == Kind::snow) {
			return set.size == Size::large ? 3 : 2;
		}
		return std::max(rain_tail(set) + 2, set.size == Size::large ? 6 : 4);
	}

	void Field::place(Kind kind, const Settings& set, const View& view, Drop& d, bool anywhere) {
		const int sy      = std::max(1, step_y16(kind, set));
		const int range_x = std::clamp(static_cast<int>(static_cast<int64_t>(step_x16(kind, set)) * view.h / sy), 0, view.w);
		const int w       = std::max(1, view.w);
		const int h       = std::max(1, view.h);
		int       x, y;
		if (anywhere) {
			x = view.scroll_x + static_cast<int>(next() % w);
			y = view.scroll_y + static_cast<int>(next() % h);
		} else {
			x = view.scroll_x - range_x + static_cast<int>(next() % (w + range_x));
			y = view.scroll_y - static_cast<int>(next() % 32);
		}
		d.x16            = x * 16;
		d.y16            = y * 16;
		d.phase          = static_cast<uint8_t>(next());
		d.splash         = -1;
		const int bottom = view.scroll_y + h;
		d.land_y         = anywhere ? y + 8 + static_cast<int>(next() % std::max(1, bottom - y))
									: view.scroll_y + h / 4 + static_cast<int>(next() % std::max(1, h * 3 / 4));
	}

	void Field::step(Kind kind, const Settings& set, const View& view, int n) {
		n = std::clamp(n, 0, max_drops);
		while (static_cast<int>(drops.size()) < n) {
			Drop d;
			place(kind, set, view, d, true);
			drops.push_back(d);
		}
		const int  sx        = step_x16(kind, set);
		const int  sy        = step_y16(kind, set);
		const int  amp       = kind == Kind::snow ? amplitude(set.size) : 0;
		const int  range_x   = std::clamp(static_cast<int>(static_cast<int64_t>(sx) * view.h / std::max(1, sy)), 0, view.w);
		const bool splashing = kind == Kind::rain && set.splashes && set.size != Size::classic;
		for (int i = 0; i < n; i++) {
			Drop& d = drops[i];
			if (d.splash >= 0) {
				if (++d.splash >= splash_ages) {
					place(kind, set, view, d, false);
				}
				continue;
			}
			d.x16 += sx + sway_table[d.phase & 15] * amp;
			d.y16 += sy;
			d.phase++;
			const int x = d.x16 / 16;
			const int y = d.y16 / 16;
			if (splashing && y >= d.land_y && y < view.scroll_y + view.h && x >= view.scroll_x && x < view.scroll_x + view.w) {
				d.splash = 0;
			} else if (
					x < view.scroll_x - range_x - 16 || x >= view.scroll_x + view.w + 16 || y < view.scroll_y - 40
					|| y >= view.scroll_y + view.h) {
				place(kind, set, view, d, false);
			}
		}
	}

	int Field::stamps(Kind kind, const Settings& set, const Drop& d, Stamp* out) {
		int n = 0;
		if (kind == Kind::snow) {
			const int  twinkle = (d.phase & 3) == 0 ? 14 : snow_bright_frame;
			const bool large   = set.size == Size::large;
			add(out, n, 0, 0, twinkle);
			if (set.size == Size::classic) {
				return n;
			}
			const int arm = snow_mid_frame;
			add(out, n, -1, 0, arm);
			add(out, n, 1, 0, arm);
			add(out, n, 0, -1, arm);
			add(out, n, 0, 1, arm);
			if (large) {
				for (const int c : {-1, 1}) {
					add(out, n, c, -1, snow_dim_frame);
					add(out, n, c, 1, snow_dim_frame);
				}
				add(out, n, -2, 0, snow_dim_frame);
				add(out, n, 2, 0, snow_dim_frame);
				add(out, n, 0, -2, snow_dim_frame);
				add(out, n, 0, 2, snow_dim_frame);
			}
			return n;
		}
		const bool large = set.size == Size::large;
		if (d.splash >= 0) {
			// A ring, flattened, that widens each tick and dims.
			const int radius = d.splash + (large ? 2 : 1);
			const int frame  = std::max(rain_dim_frame, rain_bright_frame - d.splash * 2);
			const int r1     = static_cast<int>(std::lround(radius * 0.7));
			const int r2     = static_cast<int>(std::lround(radius * 0.4));
			if (d.splash == 0) {
				add(out, n, 0, 0, rain_bright_frame);
			}
			add(out, n, radius, 0, frame);
			add(out, n, -radius, 0, frame);
			add(out, n, r1, -r2, frame);
			add(out, n, -r1, -r2, frame);
			add(out, n, r1, r2, frame);
			add(out, n, -r1, r2, frame);
			return n;
		}
		// A streak along the fall: bright at the head, dimmer behind it. The large one is two pixels thick.
		const int    tail = rain_tail(set);
		const double sx   = step_x16_rain(set) / 16.0;
		const double sy   = step_y16_rain(set) / 16.0;
		const double len  = std::max(0.001, std::sqrt(sx * sx + sy * sy));
		const double ux = sx / len, uy = sy / len;
		const bool   horizontal = std::abs(ux) > std::abs(uy);
		int          last_x = 1000, last_y = 1000;
		for (int i = 0; i <= tail; i++) {
			const int px = static_cast<int>(std::lround(-i * ux));
			const int py = static_cast<int>(std::lround(-i * uy));
			if (px == last_x && py == last_y) {
				continue;
			}
			last_x          = px;
			last_y          = py;
			const int frame = rain_bright_frame - (i * (rain_bright_frame - rain_dim_frame + 1)) / (tail + 1);
			add(out, n, px, py, frame);
			if (large && i <= tail / 2) {
				add(out, n, px + (horizontal ? 0 : 1), py + (horizontal ? 1 : 0), std::max(rain_dim_frame, frame - 1));
			}
		}
		return n;
	}

}    // namespace Weather_drops
