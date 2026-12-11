/*
 *  seasons.cc - Seasons, the game side.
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
#include "seasons.h"

#include "Configuration.h"
#include "actors.h"
#include "databuf.h"
#include "game.h"
#include "gameclk.h"
#include "gamemap.h"
#include "gamewin.h"
#include "lut_look.h"
#include "utils.h"

#include <algorithm>
#include <cstdlib>
#include <iostream>

namespace {
	constexpr const char* patch_seasons  = "<PATCH>/seasons.txt";
	bool                  option_read    = false;
	bool                  option_enabled = false;
	int                   option_percent = 100;

	void Read_option() {
		if (option_read) {
			return;
		}
		option_read = true;
		std::string enabled;
		config->value("config/video/seasons/enabled", enabled, "no");
		option_enabled = enabled == "yes";
		config->value("config/video/seasons/strength", option_percent, 100);
		option_percent = std::clamp(option_percent, 0, 100);
		// Test hook: EXULT_SEASONS=1 or 0 overrides the option.
		if (const char* env = std::getenv("EXULT_SEASONS"); env && *env) {
			option_enabled = *env != '0';
		}
	}
}    // namespace

Season_system& Season_system::get() {
	static Season_system instance;
	if (!instance.loaded) {
		instance.load();
	}
	return instance;
}

bool Season_system::wanted() {
	Read_option();
	return option_enabled;
}

void Season_system::refresh_config() {
	option_read = false;
	get().load();
}

void Season_system::load() {
	loaded = true;
	Read_option();
	on           = option_enabled;
	strength_pct = option_percent;
	data         = Seasons::Data();
	current      = Seasons::State();
	pushed       = Seasons::Look();
	Lut_look::get().set_season_grade("", 0);    // No look of ours until the first update.
	if (!on) {
		return;
	}
	std::string text;
	if (is_system_path_defined("<PATCH>") && U7exists(patch_seasons)) {
		IFileDataSource in(patch_seasons, true);
		if (in.good()) {
			in.read(text, in.getAvail());
		}
	}
	if (text.empty() && game) {
		const str_int_pair& resource = game->get_resource("files/seasons");
		if (resource.str && *resource.str) {
			IExultDataSource in(resource.str, resource.num);
			if (in.good()) {
				in.read(text, in.getAvail());
			}
		}
	}
	std::string error;
	if (!Seasons::Parse(text, data, &error) && !error.empty()) {
		std::cout << error << std::endl;
	}
	if (data.empty()) {
		return;
	}
	update();
}

void Season_system::update() {
	if (!active()) {
		return;
	}
	Game_window* gwin  = Game_window::get_instance();
	const Actor* actor = gwin ? gwin->get_main_actor() : nullptr;
	const auto*  clock = gwin ? gwin->get_clock() : nullptr;
	if (!actor || !clock || !gwin->get_map() || gwin->is_in_exult_menu()) {
		return;
	}
	update_count++;
	const Tile_coord at = actor->get_tile();
	current = Seasons::At(data, clock->get_day(), clock->get_hour(), clock->get_minute(), gwin->get_map()->get_num(), at.tx, at.ty);
	Seasons::Look want = Seasons::Look_for(data, current);
	want.strength      = want.strength * strength_pct / 100;
	if (want.strength <= 0) {
		want = Seasons::Look();
	}
	if (want.name != pushed.name || want.strength != pushed.strength) {
		pushed = want;
		Lut_look::get().set_season_grade(pushed.name, pushed.strength);
	}
}

void Season_system::fill(Environment_core::Weather_state& ws) const {
	if (!active()) {
		return;
	}
	ws.season         = static_cast<int>(current.season);
	ws.climate_season = static_cast<int>(current.climate_season);
	ws.day_of_year    = current.day_of_year;
	ws.temperature    = current.temperature;
	ws.frozen_north   = current.north;
}
