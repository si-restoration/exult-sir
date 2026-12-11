/*
 *  lut_look.cc - The chosen colour look (a .cube table) for the light overlay.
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
#ifdef HAVE_CONFIG_H
#	include <config.h>
#endif
#include "lut_look.h"

#include "Configuration.h"
#include "databuf.h"
#include "exult_flx.h"
#include "fnames.h"
#include "utils.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <iostream>
#include <iterator>
#include <sstream>

namespace {
	struct Bundled {
		const char* name;
		int         index;    // In exult.flx.
	};

	constexpr Bundled bundled[] = {
			{        "vivid",         EXULT_FLX_VIVID_CUBE},
			{    "warm_film",     EXULT_FLX_WARM_FILM_CUBE},
			{  "teal_orange",   EXULT_FLX_TEAL_ORANGE_CUBE},
			{    "storybook",     EXULT_FLX_STORYBOOK_CUBE},
			{  "faded_print",   EXULT_FLX_FADED_PRINT_CUBE},
			{"cross_process", EXULT_FLX_CROSS_PROCESS_CUBE},
			{"bleach_bypass", EXULT_FLX_BLEACH_BYPASS_CUBE},
			{        "sepia",         EXULT_FLX_SEPIA_CUBE},
			{         "noir",          EXULT_FLX_NOIR_CUBE},
			{    "posterize",     EXULT_FLX_POSTERIZE_CUBE},
			{          "ega",           EXULT_FLX_EGA_CUBE},
			{ "season_spring",  EXULT_FLX_SEASON_SPRING_CUBE},
			{ "season_summer",  EXULT_FLX_SEASON_SUMMER_CUBE},
			{ "season_autumn",  EXULT_FLX_SEASON_AUTUMN_CUBE},
			{ "season_winter",  EXULT_FLX_SEASON_WINTER_CUBE},
	};
	constexpr const char* const bundled_names[]
			= {"vivid",         "warm_film", "teal_orange", "storybook", "faded_print", "cross_process",
			   "bleach_bypass", "sepia",     "noir",        "posterize", "ega"};

	// A look name is a plain word: no path, so a name cannot reach outside <PATCH>/luts.
	bool Plain_name(const std::string& s) {
		return !s.empty() && s.size() <= 40 && std::all_of(s.begin(), s.end(), [](unsigned char c) {
			return std::isalnum(c) || c == '_' || c == '-';
		});
	}
}    // namespace

Lut_look& Lut_look::get() {
	static Lut_look instance;
	return instance;
}

const char* const* Lut_look::Bundled_names(int& count) {
	count = static_cast<int>(std::size(bundled_names));
	return bundled_names;
}

void Lut_look::reload_config() {
	std::string file     = "none";
	int         strength = 100;
	config->value("config/video/lut/file", file, "none");
	config->value("config/video/lut/strength", strength, 100);
	if (const char* env = std::getenv("EXULT_LUT"); env && *env) {
		std::string  v(env);
		const size_t comma = v.find(',');
		file               = v.substr(0, comma);
		if (comma != std::string::npos) {
			strength = std::atoi(v.c_str() + comma + 1);
		}
	}
	user_name     = file;
	user_strength = std::clamp(strength, 0, 100);
	resolve();
}

void Lut_look::set_look(const std::string& look, int strength) {
	user_name     = look;
	user_strength = std::clamp(strength, 0, 100);
	resolve();
}
void Lut_look::set_season_grade(const std::string& look, int strength) {
	const int s = std::clamp(strength, 0, 100);
	if (look == season_name && s == season_strength) {
		return;
	}
	season_name     = look;
	season_strength = s;
	resolve();
}
// The player's look wins; without one the season's look shows; without either there is none.
void Lut_look::resolve() {
	const bool user_look = !user_name.empty() && user_name != "none" && user_strength > 0;
	if (!user_look && !season_name.empty() && season_strength > 0) {
		apply(season_name, season_strength);
	} else {
		apply(user_name, user_strength);
	}
}

// Loads only on a change of the name; a change of strength alone keeps the table.
void Lut_look::apply(const std::string& new_name, int strength) {
	const bool none = new_name.empty() || new_name == "none";
	if (none) {
		if (name != "none" || table.size != 0 || strength != strength_pct) {
			name         = "none";
			strength_pct = strength;
			table        = Lut_core::Table();    // Frees the table.
			key++;
		}
		return;
	}
	if (new_name != name || !table.valid()) {
		table = Lut_core::Table();
		name  = new_name;
		if (!load(new_name)) {
			name  = "none";
			table = Lut_core::Table();
		}
	}
	strength_pct = strength;
	key++;
}

bool Lut_look::load(const std::string& look) {
	std::string text;
	bool        found = false;
	if (Plain_name(look)) {
		const std::string path = std::string(PATCH_LUTS_DIR) + look + ".cube";
		if (U7exists(path.c_str())) {
			if (auto in = U7open_in(path.c_str(), true)) {
				std::ostringstream ss;
				ss << in->rdbuf();
				text  = ss.str();
				found = true;
			}
		}
		if (!found) {
			for (const auto& b : bundled) {
				if (look != b.name) {
					continue;
				}
				try {
					IExultDataSource ds(File_spec(BUNDLE_CHECK(BUNDLE_EXULT_FLX, EXULT_FLX)), b.index);
					if (ds.good() && ds.getSize() > 0) {
						text.assign(reinterpret_cast<const char*>(ds.getPtr()), ds.getSize());
						found = true;
					}
				} catch (const std::exception& e) {
					std::cerr << "LUT: cannot read the bundled look " << look << ": " << e.what() << std::endl;
				}
				break;
			}
		}
	}
	if (!found) {
		std::cout << "LUT: " << look << " not found, no look" << std::endl;
		return false;
	}
	std::string err;
	if (!Lut_core::Parse(text, table, &err)) {
		std::cout << "LUT: " << look << ".cube ignored, " << err << std::endl;
		return false;
	}
	return true;
}
