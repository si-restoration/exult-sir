/*
 *  environment.h - Environment foundation: the roof map, region table, window list, material classes
 *  and weather state that later weather, particle, colour and cave effects read.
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
#ifndef ENVIRONMENT_H
#define ENVIRONMENT_H
#include "environment_core.h"

#include <string>
#include <vector>

/*
 *  Data and read-only queries; it draws nothing. Off unless config/video/environment/enabled is yes
 *  (nothing is read, allocated or hooked then, and the output equals stock). When on:
 *   - the roof map reads the occlusion grid (shadedgrid.h), which the option turns on. A column is
 *     sheltered when a roof or floor shape (the grid's roof rows, data) or a ceiling is over it; the map
 *     is kept while the roof is hidden. It is rebuilt when the grid's generation changes, on the first
 *     query after that, not every frame;
 *   - the region, window and material tables come from <PATCH>/environment.txt (environment_core.h);
 *   - the weather state follows the running rain, snow and fog effects.
 *  Debug: config/video/environment/dump_dir writes a text dump per "env-dump" step of a headless
 *  script (Mui_selftest) and not otherwise.
 */
struct Environment_window {
	int                      tx = 0, ty = 0, lift = 0;
	int                      shape = 0, frame = 0;
	Environment_core::Facing facing = Environment_core::Facing::any;
	uint8_t                  r = 255, g = 255, b = 255;
	int                      strength = 100;
};

class Environment {
public:
	static Environment& get();
	// config/video/environment/enabled (read once; the occlusion grid asks this when it is created).
	static bool wanted();
	// config/video/roof_map/weather (read once): rain and snow are kept off sheltered tiles. It also turns the grid on.
	static bool weather_wanted();

	// Drops tested and hidden by the weather consumer (effects.cc), for the dump and the headless counters.
	void count_drops(long long tested, long long hidden) {
		drops_tested += tested;
		drops_hidden += hidden;
	}

	long long get_drops_tested() const {
		return drops_tested;
	}

	long long get_drops_hidden() const {
		return drops_hidden;
	}

	long long get_roof_builds() const {
		return roof_builds;
	}

	// On and the grid is running.
	bool active() const;
	// ---- Roof map (world tiles; a tile outside the grid is open)
	// Column bits (Environment_core::col_*) of a tile.
	uint8_t columns(int tx, int ty);

	bool sheltered(int tx, int ty) {
		return (columns(tx, ty) & Environment_core::col_shelter) != 0;
	}

	// Shelter 0 to 255 with the fade round the walls (a box blur of fade_tiles).
	uint8_t shelter(int tx, int ty);
	// Fill out (w * h bytes, row by row) with the shelter of the tile rectangle.
	void roof_rect(int tx, int ty, int w, int h, uint8_t* out);
	// ---- Region table (hour -1: the game clock's)
	const Environment_core::Region* region_at(int tx, int ty, int hour = -1);
	// ---- Window list
	std::vector<Environment_window> windows_in(int tx, int ty, int w, int h);
	// ---- Material classes
	Environment_core::Material material_of(int shape, int frame);
	// The class of the top thing on a tile: the highest listed object, else the ground shape.
	Environment_core::Material material_at(int tx, int ty);
	// ---- Weather state (one owner; refreshed at most every 100 ms)
	const Environment_core::Weather_state& weather();

	// ---- Data and debug
	const Environment_core::Data& data() const {
		return table;
	}

	int fade_tiles() const {
		return fade;
	}

	// Write <dump_dir>/env-LABEL.txt around the Avatar (nothing when the dump key is empty). Returns a one line summary.
	std::string dump(const std::string& label);
	// Read the option and the data again.
	static void refresh_config();

private:
	Environment() = default;
	void                   load();
	bool                   refresh_roof();
	bool                   loaded = false;
	bool                   on     = false;
	Environment_core::Data table;
	int                    fade = Environment_core::default_fade_tiles;
	std::string            dump_dir;
	// Roof map of the grid's extent.
	int                  roof_generation = -1;
	int                  origin_tx = 0, origin_ty = 0, size_x = 0, size_y = 0;
	std::vector<uint8_t> cols, soft;
	double               last_roof_ms = 0.0;
	long long            roof_builds  = 0;
	long long            drops_tested = 0, drops_hidden = 0;
	// Weather.
	Environment_core::Weather_state state;
	unsigned                        weather_ticks   = 0;
	bool                            weather_started = false;
};
#endif
