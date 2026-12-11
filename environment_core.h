/*
 *  environment_core.h - Environment foundation, the pure parts.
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
#ifndef ENVIRONMENT_CORE_H
#define ENVIRONMENT_CORE_H
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

/*
 *  The shared data that weather, particle, colour and cave effects read: a roof map, a region table,
 *  a window list, a material class table and the weather state. This file is arithmetic and parsing
 *  only (no SDL, no game files), so it is tested alone (environment_test.cc) and its per-tile work
 *  can move to another core or a GPU pass. The game side is environment.h.
 *
 *  Data file <PATCH>/environment.txt, one entry per line, '#' starts a comment:
 *    fade_tiles N                      roof edge fade width in tiles (0 to 8, default 3)
 *    snow_fill S, snow_melt S          seconds for snow cover to build up and to melt away (default 120, 240)
 *    wet_fill S, wet_dry S             seconds for wetness to build up and to dry (default 20, 90)
 *    region MAP X0 Y0 X1 Y1 NAME [FROM-TO]
 *                                      tiles X0..X1, Y0..Y1 of map MAP, both ends included. NAME has no
 *                                      spaces. FROM-TO are game hours 0 to 23 in which the row applies
 *                                      (20-6 wraps midnight); no hours means all day. The first row that
 *                                      holds the tile and the hour wins.
 *    window SHAPE FRAME FACING R G B [STRENGTH]
 *                                      a lit window or light shaft. FRAME is a number or *. FACING is
 *                                      north, east, south, west or any. R G B 0 to 255, STRENGTH 0 to 100
 *                                      (default 100).
 *    material CLASS SHAPE FRAME        the material class of a shape (ground shapes too). FRAME is a
 *                                      number or *. A row for a frame beats the row for all frames.
 *  A shape's frame is taken as frame & 31, as shaded_grid.txt does.
 */
namespace Environment_core {
	// ---- Material classes
	enum class Material : uint8_t {
		unknown = 0,
		stone,
		mud,
		wood,
		snow,
		water,
		grass,
		roof,
		leaves,
		glass,
		person,
		sand,
		ice,
		metal,
		count
	};
	const char* Material_name(Material m);
	bool        Material_from_name(const std::string& name, Material& out);
	enum class Facing : uint8_t {
		any = 0,
		north,
		east,
		south,
		west
	};
	const char* Facing_name(Facing f);
	// ---- Data
	constexpr int default_fade_tiles = 3;
	constexpr int max_fade_tiles     = 8;

	struct Region {
		int         map = 0;
		int         x0 = 0, y0 = 0, x1 = 0, y1 = 0;
		std::string name;
		int         from = 0, to = 0;    // Game hours; used when timed.
		bool        timed = false;
	};

	struct Window_row {
		int     shape  = 0;
		int     frame  = -1;    // -1: all frames.
		Facing  facing = Facing::any;
		uint8_t r = 255, g = 255, b = 255;
		int     strength = 100;
	};

	struct Rates {
		float snow_fill_s = 120.0f;
		float snow_melt_s = 240.0f;
		float wet_fill_s  = 20.0f;
		float wet_dry_s   = 90.0f;
	};

	struct Data {
		std::vector<Region>                 regions;
		std::vector<Window_row>             windows;
		std::unordered_map<int, Window_row> window_index;    // shape << 6 | frame & 31, 63 for all.
		std::unordered_map<int, Material>   materials;       // Same key.
		size_t                              material_rows = 0;
		Rates                               rates;
		int                                 fade_tiles = default_fade_tiles;

		bool empty() const {
			return regions.empty() && windows.empty() && materials.empty();
		}
	};

	// Parse the file text. False (with "line N: why" in error, if given) on a bad line; out is then empty.
	bool Parse(const std::string& text, Data& out, std::string* error = nullptr);
	// The region of a tile at a game hour, or null.
	const Region* Region_at(const Data& data, int map, int tx, int ty, int hour);
	// The window row of a shape and frame, or null.
	const Window_row* Window_for(const Data& data, int shape, int frame);
	// The material class of a shape and frame (unknown when not listed).
	Material Material_for(const Data& data, int shape, int frame);
	// ---- Roof map
	// Per column classes (bit set).
	constexpr uint8_t col_roof    = 1;    // A roof or floor shape (the data's roof rows) overhead.
	constexpr uint8_t col_ceiling = 2;    // Something solid overhead with clear space under it (a porch, a cave roof).
	constexpr uint8_t col_canopy  = 4;    // A tree crown overhead (shade, not shelter).
	constexpr uint8_t col_shelter = col_roof | col_ceiling;
	// The occlusion grid's cell layout (shadedgrid.h): RG8, texel (x, y, z) at ((z * sy + y) * sx + x) * 2, byte 0 the
	// opacity, byte 1 the flags. The flag values are checked against shadedgrid.h in environment.cc.
	constexpr uint8_t cell_flag_roof   = 0x04;
	constexpr uint8_t cell_flag_floor  = 0x08;
	constexpr uint8_t cell_flag_canopy = 0x20;

	struct Cells {
		const uint8_t* rg = nullptr;
		int            sx = 0, sy = 0, sz = 0;
	};

	struct Roof_params {
		int threshold        = 128;    // Opacity that counts as cover.
		int min_ceiling_lift = 2;      // A ceiling is at least this high.
	};

	// Classify every column of the cells; out gets sx * sy bytes of col_* bits.
	void Classify_columns(const Cells& cells, const Roof_params& params, std::vector<uint8_t>& out);
	// The shelter around each tile: the share (0 to 255) of the tiles within radius of it that are sheltered, a box blur,
	// so weather fades in over a few tiles at the walls. Tiles outside the grid are open. radius 0 gives 255 or 0.
	void Fade_shelter(const std::vector<uint8_t>& columns, int sx, int sy, int radius, std::vector<uint8_t>& soft);

	// ---- Weather drops over sheltered tiles
	// A drop is shown when the low 8 bits of a hash of its key are at least the shelter (0 to 255): shelter 0 shows every
	// drop, 255 hides every drop, and in between the share shown falls evenly. The same key always gives the same answer,
	// so a drop does not flicker while the shelter stays the same.
	bool Drop_shown(uint8_t shelter, uint32_t drop_key);
	// The world tile (lift 0, 8 pixels a tile) under an absolute pixel.
	void Drop_tile(int abs_px, int abs_py, int& tx, int& ty);

	// ---- Weather state
	struct Weather_state {
		float snow    = 0.0f;    // Snow cover 0 to 1.
		float wet     = 0.0f;    // Wetness 0 to 1.
		int   wind    = 100;     // Wind scalar in percent (the weather drops' wind setting).
		bool  raining = false, snowing = false, fog = false;
		// The seasons (seasons.h) fill these once per game minute while the option is on; otherwise they keep these values.
		int   season         = -1;       // The calendar's season: 0 spring, 1 summer, 2 autumn, 3 winter; -1 none.
		int   climate_season = -1;       // The season of the place: winter all year in the frozen north.
		int   day_of_year    = -1;       // 0-based day of the year; -1 none.
		float temperature    = 0.0f;     // Celsius, valid while season >= 0.
		bool  frozen_north   = false;    // The Avatar is above the climate line.
	};

	struct Weather_input {
		bool rain = false, snow = false, fog = false;
		int  wind = 100;
	};

	// Move the state seconds on with the inputs held. Snow cover builds while it snows and melts otherwise; wetness builds
	// while it rains and dries otherwise. Snow melts twice as fast in rain.
	void Weather_step(Weather_state& state, const Weather_input& in, const Rates& rates, float seconds);
}    // namespace Environment_core
#endif
