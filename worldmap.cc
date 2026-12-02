/*
Copyright (C) 2026 The Exult Team
This program is free software; you can redistribute it and/or
modify it under the terms of the GNU General Public License
as published by the Free Software Foundation; either version 2
of the License, or (at your option) any later version.
This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.
You should have received a copy of the GNU General Public License
along with this program; if not, write to the Free Software
Foundation, Inc., 59 Temple Place - Suite 330, Boston, MA  02111-1307, USA.
*/
#ifdef HAVE_CONFIG_H
#	include <config.h>
#endif
#include "worldmap.h"

#include "Configuration.h"
#include "actors.h"
#include "databuf.h"
#include "fnames.h"
#include "game.h"
#include "gamewin.h"
#include "questlog.h"
#include "utils.h"

#include <exception>
#include <iostream>

namespace {
	int enabled_cache = -1;    // -1 = not read yet.

	bool read_enabled() {
		std::string yn;
		config->value("config/video/worldmap/enabled", yn, "no");
		return yn == "yes";
	}

	void report(const std::vector<std::string>& errors) {
		for (const std::string& e : errors) {
			std::cerr << "World map: " << e << std::endl;
		}
	}
}    // namespace

World_map& World_map::get() {
	static World_map instance;
	return instance;
}

bool World_map::enabled() {
	if (enabled_cache < 0) {
		enabled_cache = read_enabled() ? 1 : 0;
	}
	return enabled_cache != 0;
}

bool World_map::quest_markers_on() {
	std::string yn;
	config->value("config/video/worldmap/quest_markers", yn, "yes");
	return yn != "no";
}

void World_map::refresh_config() {
	const bool was = enabled_cache > 0;
	enabled_cache  = read_enabled() ? 1 : 0;
	if (!was && enabled_cache) {
		load_places();
		reveal_round_avatar();
	}
}

void World_map::clear() {
	explored.clear();
	place_data.clear();
	geography.clear();
	places_loaded = false;
	rev++;
}

// <PATCH>/worldmap_si.txt, else the copy bundled in exult_si.flx (data/si/worldmap_si.txt): the overworld's place
// on the picture. Only Serpent Isle has one; other games keep the cheat map's layout.
void World_map::load_geo() {
	geography.clear();
	if (Game::get_game_type() == SERPENT_ISLE) {
		std::vector<std::string> errors;
		std::string              text;
		if (is_system_path_defined("<PATCH>") && U7exists(PATCH_WORLDMAP_GEO)) {
			IFileDataSource in(PATCH_WORLDMAP_GEO, true);
			if (in.good()) {
				in.read(text, in.getAvail());
			}
		} else if (game) {
			const str_int_pair& resource = game->get_resource("files/worldmap");
			if (resource.str && *resource.str) {
				IExultDataSource in(resource.str, resource.num);
				if (in.good()) {
					in.read(text, in.getAvail());
				}
			}
		}
		geography.parse_text(text, "worldmap_si.txt", errors);
		report(errors);
	}
	explored.set_filter([this](int map, int cx, int cy) {
		return overworld(
				map, cx * World_store::tiles_per_chunk + World_store::tiles_per_chunk / 2,
				cy * World_store::tiles_per_chunk + World_store::tiles_per_chunk / 2);
	});
}

void World_map::load_places() {
	if (places_loaded) {
		return;
	}
	places_loaded = true;
	load_geo();
	place_data.clear();
	if (!is_system_path_defined("<PATCH>") || !U7exists(PATCH_QUEST_PLACES)) {
		return;
	}
	try {
		auto in = U7open_in(PATCH_QUEST_PLACES, true);
		if (in) {
			std::vector<std::string> errors;
			place_data.parse(*in, "quest_places.txt", errors);
			report(errors);
		}
	} catch (const std::exception& e) {
		std::cerr << "World map: cannot read quest_places.txt: " << e.what() << std::endl;
		place_data.clear();
	}
}

void World_map::reveal_round_avatar() {
	Game_window* gwin = Game_window::get_instance();
	Actor*       av   = gwin ? gwin->get_main_actor() : nullptr;
	if (!av || !av->get_chunk()) {
		return;
	}
	const Tile_coord t = av->get_tile();
	on_move(av->get_map_num(), t.tx, t.ty);
}

void World_map::load() {
	clear();
	refresh_config();
	if (!enabled()) {
		return;
	}
	load_places();
	if (U7exists(GAMEDAT_WORLDMAP)) {
		try {
			auto in = U7open_in(GAMEDAT_WORLDMAP, true);
			if (in) {
				std::vector<std::string> errors;
				explored.read(*in, &errors);
				report(errors);
			}
		} catch (const std::exception& e) {
			std::cerr << "World map: cannot read worldmap.dat: " << e.what() << std::endl;
			explored.clear();
		}
	}
	reveal_round_avatar();
	rev++;
}

void World_map::write() {
	if (!enabled() || explored.empty()) {
		// Nothing of ours goes into a save made with the map off.
		if (U7exists(GAMEDAT_WORLDMAP)) {
			U7remove(GAMEDAT_WORLDMAP);
		}
		return;
	}
	try {
		auto out = U7open_out(GAMEDAT_WORLDMAP, true);
		if (out) {
			explored.write(*out);
		}
	} catch (const std::exception& e) {
		std::cerr << "World map: cannot write worldmap.dat: " << e.what() << std::endl;
	}
}

void World_map::on_move(int map, int tx, int ty) {
	if (!enabled()) {
		return;
	}
	if (overworld(map, tx, ty)) {
		// Remember the last surface tile: the way in, should the Avatar go below ground.
		explored.set_surface(tx, ty);
	}
	int changed = explored.reveal_disc(map, tx / World_store::tiles_per_chunk, ty / World_store::tiles_per_chunk, sight_radius);
	if (const Region_row* r = place_data.region_at(map, tx, ty)) {
		changed += explored.visit_place(r->name) ? 1 : 0;
	}
	if (changed) {
		rev++;
	}
}

int World_map::reveal_area(int map, int x0, int y0, int x1, int y1) {
	if (!enabled()) {
		return 0;
	}
	const int n = explored.reveal_rect_tiles(map, x0, y0, x1, y1);
	rev += n ? 1 : 0;
	return n;
}

int World_map::reveal_place(const std::string& name) {
	if (!enabled()) {
		return 0;
	}
	const Region_row* r = place_data.find_region(name);
	if (!r) {
		return 0;
	}
	explored.visit_place(r->name);
	explored.reveal_rect_tiles(0, r->x0, r->y0, r->x1, r->y1);
	rev++;
	return 1;
}

int World_map::reveal_quests() {
	if (!enabled()) {
		return 0;
	}
	int n = 0;
	for (const Place_row* row : markers()) {
		n += explored.reveal_disc(
				row->map, row->x / World_store::tiles_per_chunk, row->y / World_store::tiles_per_chunk, quest_radius);
	}
	rev += n ? 1 : 0;
	return n;
}

bool World_map::add_pin(int map, int tx, int ty, const std::string& label) {
	if (!enabled() || int(explored.pins().size()) >= max_pins) {
		return false;
	}
	explored.add_pin(map, tx, ty, label.substr(0, max_pin_label));
	rev++;
	return true;
}

bool World_map::remove_pin(int index) {
	if (!enabled() || !explored.remove_pin(index)) {
		return false;
	}
	rev++;
	return true;
}

const std::string& World_map::tracked() const {
	static const std::string none;
	return enabled() ? explored.tracked_quest() : none;
}

void World_map::set_tracked(const std::string& quest) {
	if (!enabled() || quest == explored.tracked_quest()) {
		return;
	}
	explored.set_tracked(quest);
	rev++;
}

std::vector<const Place_row*> World_map::markers() {
	if (!enabled() || !quest_markers_on()) {
		return {};
	}
	Quest_log& log = Quest_log::get_instance();
	return visible_markers(place_data, log.get_defs(), log.get_state(), log.world(), Quest_log::show_all());
}

void World_map::set_reveal_all(bool on) {
	if (!enabled() || explored.show_all() == on) {
		return;
	}
	explored.set_show_all(on);
	rev++;
}

bool World_map::reveal_all() {
	return enabled() && get().explored.show_all();
}

bool World_map::surface_for(int map, int tx, int ty, int& sx, int& sy) const {
	if (overworld(map, tx, ty)) {
		sx = tx;
		sy = ty;
		return true;
	}
	if (explored.surface(sx, sy)) {
		return true;
	}
	return geography.nearest_entrance(tx, ty, sx, sy);
}
