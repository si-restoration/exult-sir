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

#ifndef WEATHERDROPS_H
#define WEATHERDROPS_H

#include <cstdint>
#include <vector>

/*
 *  Larger, better rain and snow: the drawing pass.
 *
 *  Self-contained: it knows nothing of the game, SDL or the config. A caller gives it the
 *  settings and the visible area; it moves the drops (in absolute game pixels) and lists, for
 *  each drop, the stock sprite pixels to stamp. Exult's own drops are single sprite pixels
 *  (sprites.vga frames 3-6 rain, 13-20 snow); a larger drop is several of them. With stock
 *  settings the engine does not use this pass at all.
 */
namespace Weather_drops {

	enum class Size : int {
		classic = 0,
		larger  = 1,
		large   = 2
	};
	enum class Kind : int {
		rain,
		snow
	};

	struct Settings {
		Size size     = Size::classic;
		int  density  = 100;      // % of the stock number of drops, 25..300
		int  speed    = 100;      // % of the stock fall speed, 25..300
		int  wind     = 100;      // % of the stock sideways drift, 0..200
		bool splashes = false;    // Rain lands in splashes (needs a larger size).

		// Is everything as in stock Exult, so the stock code draws the drops?
		bool is_stock() const {
			return size == Size::classic && density == 100 && speed == 100 && wind == 100;
		}
	};

	// Sprite frames (sprites.vga shape 0) the stamps use.
	constexpr int rain_dim_frame    = 3;     // Darkest rain colour.
	constexpr int rain_bright_frame = 6;     // Brightest rain colour.
	constexpr int snow_bright_frame = 13;    // Brightest flake pixel.
	constexpr int snow_mid_frame    = 15;    // Dimmer flake pixel.
	constexpr int snow_dim_frame    = 18;    // Dimmest flake pixel.
	constexpr int max_stamps        = 24;    // Most stamps for one drop.
	constexpr int max_drops         = 600;
	constexpr int stock_rain_step   = 6;    // Stock pixels a drop moves per tick, both ways.
	constexpr int stock_snow_step   = 1;

	// One sprite pixel of a drop, relative to the drop's position.
	struct Stamp {
		int dx    = 0;
		int dy    = 0;
		int frame = 0;
	};

	// One drop. Positions are absolute game pixels in 1/16 pixel.
	struct Drop {
		int32_t x16    = 0;
		int32_t y16    = 0;
		int32_t land_y = 0;     // Rain with splashes: absolute row where it lands.
		uint8_t phase  = 0;     // Flake sway and twinkle phase.
		int8_t  splash = -1;    // Splash age (0 up), or -1 while falling.
	};

	// The visible area, in game pixels: its size and the absolute pixel of its top left corner.
	struct View {
		int w = 0, h = 0;
		int scroll_x = 0, scroll_y = 0;
	};

	class Field {
	public:
		explicit Field(uint32_t seed = 1) : rng(seed ? seed : 1) {}

		// Move the first n drops one tick (adds drops at random places as n grows).
		void step(Kind kind, const Settings& set, const View& view, int n);
		// The stamps of drop d; returns how many (up to max_stamps).
		static int stamps(Kind kind, const Settings& set, const Drop& d, Stamp* out);
		// Furthest a stamp of any drop lies from the drop's position, in pixels.
		static int reach(Kind kind, const Settings& set);
		// Fall per tick in 1/16 pixel.
		static int step_x16(Kind kind, const Settings& set);
		static int step_y16(Kind kind, const Settings& set);

		const std::vector<Drop>& all() const {
			return drops;
		}

	private:
		std::vector<Drop> drops;
		uint32_t          rng;

		uint32_t next() {    // xorshift32
			rng ^= rng << 13;
			rng ^= rng >> 17;
			rng ^= rng << 5;
			return rng;
		}

		void place(Kind kind, const Settings& set, const View& view, Drop& d, bool anywhere);
	};

}    // namespace Weather_drops

#endif
