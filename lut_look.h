/*
 *  lut_look.h - The chosen colour look (a .cube table) for the light overlay.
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
#ifndef LUT_LOOK_H
#define LUT_LOOK_H
#include "lut_core.h"

#include <atomic>
#include <string>

/*
 *  The game side of the colour looks (docs/lut_looks.md): reads
 *  config/video/lut/{file,strength}, loads the table when the choice changes
 *  and keeps it for the overlay's colour pass (Shaded_cpu::colour_rows).  With
 *  no look chosen nothing is loaded or allocated.
 */
class Lut_look {
public:
	static Lut_look& get();
	// Reads the config again (the Options apply path calls this); EXULT_LUT=NAME[,STRENGTH] overrides it.
	void reload_config();
	// Chooses a look by name and strength (Mui_selftest and tests); the config is left alone.
	void set_look(const std::string& name, int strength);

	// The season's look (seasons.h): used while the player has chosen no look of their own (a look at strength 0 is none).
	// An empty name or strength 0 takes it away. Never called while the seasons option is off.
	void set_season_grade(const std::string& look, int strength);
	// A look is chosen, its strength is above 0 and its table is loaded.
	bool active() const {
		return strength_pct > 0 && table.valid();
	}

	const Lut_core::Table* get_table() const {
		return active() ? &table : nullptr;
	}

	int get_strength() const {
		return strength_pct;
	}

	// Changes whenever the look or its strength does.
	unsigned get_key() const {
		return key;
	}

	const std::string& get_name() const {
		return name;
	}

	// Pixels graded since the counter was reset: 0 while no look is on.
	long pixels() const {
		return pixels_graded.load(std::memory_order_relaxed);
	}

	void add_pixels(long n) {
		pixels_graded.fetch_add(n, std::memory_order_relaxed);
	}

	void reset_pixels() {
		pixels_graded.store(0, std::memory_order_relaxed);
	}

	// Names of the bundled looks, for the Options row.
	static const char* const* Bundled_names(int& count);

private:
	Lut_look() {
		reload_config();
	}

	void              apply(const std::string& new_name, int strength);
	void              resolve();
	bool              load(const std::string& look);
	std::string       name         = "none";
	int               strength_pct = 100;
	std::string       user_name    = "none";    // What the player chose (config or set_look).
	int               user_strength = 100;
	std::string       season_name;                // The seasons' look, empty for none.
	int               season_strength = 0;
	unsigned          key          = 0;
	Lut_core::Table   table;
	std::atomic<long> pixels_graded{0};
};
#endif
