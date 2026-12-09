/*
 *  sun_tint.h - The colour of the sun through the day (pure functions).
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
#ifndef SUN_TINT_H
#define SUN_TINT_H
#include <cstdint>
#include <iosfwd>
#include <string>
#include <vector>

/*
 *  The ramp is data (data/sun_tint.txt, or <PATCH>/sun_tint.txt): the colour
 *  the light takes at an hour, for sunlit surfaces (also the palette tint
 *  of Classic) and for surfaces in the sun's shade.  This is plain data and
 *  pure functions: no SDL and no game state, so a pass over a palette or a
 *  frame can run on any core.  See docs/sun_tint.md.
 */
namespace Sun_tint {
	// A multiplier per channel, 1 = unchanged.
	struct Rgb {
		float r = 1.0f;
		float g = 1.0f;
		float b = 1.0f;

		bool neutral() const {
			return r == 1.0f && g == 1.0f && b == 1.0f;
		}
	};

	struct Row {
		float hour = 0.0f;    // 0 up to, not including, 24.
		Rgb   colour;
	};

	struct Ramp {
		std::vector<Row> sun;                     // Sunlit surfaces; the palette tint.
		std::vector<Row> shade;                   // Surfaces in the sun's shade (empty: as the sun's).
		float            overcast_keep = 0.4f;    // Share of the tint left under cloud.
		float            fog_keep      = 0.3f;    // Share of the tint left in fog.

		bool empty() const {
			return sun.empty();
		}
	};

	// Read a ramp. Rows are "sun hour=H r=R g=G b=B" and "shade ..." (percent,
	// 100 = unchanged), "overcast keep=P" and "fog keep=P" (percent); '#'
	// starts a comment. Bad lines are skipped and described in warnings.
	Ramp load(std::istream& in, std::vector<std::string>* warnings = nullptr);
	// The ramp's colour at a time, rows joined round the clock (the last row
	// to the first, across midnight). No rows: unchanged.
	Rgb sample(const std::vector<Row>& rows, int hour, int minute);
	// Scale a colour's distance from 1 by strength (0..1) and keep (0..1),
	// then keep its luminance at 1 (Rec. 601 weights, as the palette sums).
	Rgb finish(const Rgb& c, float strength, float keep);
	// The colour to apply: sample, then finish, with the weather's keep.
	Rgb tint_at(const Ramp& ramp, bool shade, int hour, int minute, float strength, bool overcast, bool fog);
	// Blend two colours, t 0 (a) to 1 (b).
	Rgb mix(const Rgb& a, const Rgb& b, float t);
	// in768 (6-bit palette) times c into out768, entry 0 copied, scaled so the
	// palette's total luminance is as it was (to 0.1%, short of the 63 clamp).
	void apply_palette(const uint8_t* in768, const Rgb& c, uint8_t* out768);
	// A colour as 0..256 fixed point per channel (256 = unchanged), for the
	// frame pass.
	void to_fixed(const Rgb& c, int out[3]);
}    // namespace Sun_tint
#endif
