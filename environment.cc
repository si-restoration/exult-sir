/*
 *  environment.cc - Environment foundation: the roof map, region table, window list, material classes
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
#ifdef HAVE_CONFIG_H
#	include <config.h>
#endif
#include "environment.h"

#include "Configuration.h"
#include "actors.h"
#include "chunks.h"
#include "databuf.h"
#include "effects.h"
#include "exult.h"
#include "gameclk.h"
#include "gamemap.h"
#include "gamewin.h"
#include "items.h"
#include "objiter.h"
#include "objs.h"
#include "seasons.h"
#include "shadedgrid.h"
#include "shadedlight.h"
#include "shadedweather.h"
#include "shapeinf.h"
#include "utils.h"

#include <SDL3/SDL_timer.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>

// The grid's cell flags must match the copies in environment_core.h.
static_assert(Environment_core::cell_flag_roof == shaded_cell_roof);
static_assert(Environment_core::cell_flag_floor == shaded_cell_floor);
static_assert(Environment_core::cell_flag_canopy == shaded_cell_canopy);

using namespace Environment_core;

namespace {
	constexpr int chunk_tiles = c_tiles_per_chunk;
	constexpr int refresh_ms  = 100;

	bool enabled_option = false;
	bool weather_option = false;
	bool option_read    = false;

	void Read_option() {
		if (option_read) {
			return;
		}
		option_read = true;
		std::string value;
		std::string weather_value;
		if (config) {
			config->value("config/video/environment/enabled", value, "no");
			config->value("config/video/roof_map/weather", weather_value, "no");
		}
		enabled_option = value == "yes";
		weather_option = weather_value == "yes";
	}

	inline int Wrap(int v, int m) {
		v %= m;
		return v < 0 ? v + m : v;
	}
}    // namespace

Environment& Environment::get() {
	static Environment instance;
	if (!instance.loaded) {
		instance.load();
	}
	return instance;
}

bool Environment::wanted() {
	Read_option();
	return enabled_option || weather_option;
}

bool Environment::weather_wanted() {
	Read_option();
	return weather_option;
}

void Environment::refresh_config() {
	option_read      = false;
	Environment& env = get();
	env.loaded       = false;
	env.load();
}

void Environment::load() {
	loaded = true;
	Read_option();
	on    = enabled_option || weather_option;
	table = Data();
	fade  = default_fade_tiles;
	dump_dir.clear();
	roof_generation = -1;
	drops_tested = drops_hidden = 0;
	cols.clear();
	soft.clear();
	weather_started = false;
	state           = Weather_state();
	if (!on) {
		return;
	}
	if (is_system_path_defined("<PATCH>") && U7exists("<PATCH>/environment.txt")) {
		try {
			IFileDataSource ds("<PATCH>/environment.txt", true);
			if (ds.good()) {
				std::string text;
				ds.read(text, ds.getAvail());
				std::string error;
				if (Parse(text, table, &error)) {
					std::cout << "ENVIRONMENT: " << table.regions.size() << " regions, " << table.windows.size() << " windows, "
							  << table.material_rows << " materials from <PATCH>/environment.txt" << std::endl;
				} else {
					std::cout << "ENVIRONMENT: <PATCH>/environment.txt ignored, " << error << std::endl;
				}
			}
		} catch (const std::exception& err) {
			std::cout << "ENVIRONMENT: could not read <PATCH>/environment.txt: " << err.what() << std::endl;
		}
	}
	fade = table.fade_tiles;
	if (config) {
		int value = -1;
		config->value("config/video/environment/fade_tiles", value, -1);
		if (value >= 0) {
			fade = std::clamp(value, 0, max_fade_tiles);
		}
		config->value("config/video/environment/dump_dir", dump_dir, "");
	}
	if (!dump_dir.empty()) {
		std::error_code ec;
		std::filesystem::create_directories(dump_dir, ec);
		if (ec) {
			std::cout << "ENVIRONMENT: could not create dump folder " << dump_dir << ": " << ec.message() << std::endl;
			dump_dir.clear();
		}
	}
}

bool Environment::active() const {
	return on && Shaded_grid::active != nullptr;
}

/*
 *  Roof map.
 */
bool Environment::refresh_roof() {
	Shaded_grid* grid = on ? Shaded_grid::active : nullptr;
	if (!grid) {
		return false;
	}
	grid->sync();
	const int generation = grid->get_params().generation;
	if (generation == roof_generation && !cols.empty()) {
		return true;
	}
	const auto                start = std::chrono::steady_clock::now();
	const Shaded_grid_volume& vol   = grid->get_volume();
	Cells                     cells{vol.cells.data(), vol.size_x, vol.size_y, vol.size_z};
	Classify_columns(cells, Roof_params(), cols);
	Fade_shelter(cols, vol.size_x, vol.size_y, fade, soft);
	origin_tx       = vol.origin_tx;
	origin_ty       = vol.origin_ty;
	size_x          = vol.size_x;
	size_y          = vol.size_y;
	roof_generation = generation;
	last_roof_ms    = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
	roof_builds++;
	return !cols.empty();
}

uint8_t Environment::columns(int tx, int ty) {
	if (!refresh_roof()) {
		return 0;
	}
	const int x = Wrap(tx - origin_tx, c_num_tiles);
	const int y = Wrap(ty - origin_ty, c_num_tiles);
	if (x >= size_x || y >= size_y) {
		return 0;
	}
	return cols[static_cast<size_t>(y) * size_x + x];
}

uint8_t Environment::shelter(int tx, int ty) {
	if (!refresh_roof()) {
		return 0;
	}
	const int x = Wrap(tx - origin_tx, c_num_tiles);
	const int y = Wrap(ty - origin_ty, c_num_tiles);
	if (x >= size_x || y >= size_y) {
		return 0;
	}
	return soft[static_cast<size_t>(y) * size_x + x];
}

void Environment::roof_rect(int tx, int ty, int w, int h, uint8_t* out) {
	const bool have = refresh_roof();
	for (int j = 0; j < h; j++) {
		for (int i = 0; i < w; i++) {
			uint8_t v = 0;
			if (have) {
				const int x = Wrap(tx + i - origin_tx, c_num_tiles);
				const int y = Wrap(ty + j - origin_ty, c_num_tiles);
				if (x < size_x && y < size_y) {
					v = soft[static_cast<size_t>(y) * size_x + x];
				}
			}
			out[static_cast<size_t>(j) * w + i] = v;
		}
	}
}

/*
 *  Region table.
 */
const Region* Environment::region_at(int tx, int ty, int hour) {
	if (!on || table.regions.empty()) {
		return nullptr;
	}
	Game_window* gwin = Game_window::get_instance();
	if (hour < 0) {
		hour = gwin && gwin->get_clock() ? gwin->get_clock()->get_hour() : 12;
	}
	return Region_at(table, gwin && gwin->get_map() ? gwin->get_map()->get_num() : 0, tx, ty, hour);
}

/*
 *  Window list.
 */
std::vector<Environment_window> Environment::windows_in(int tx, int ty, int w, int h) {
	std::vector<Environment_window> found;
	Game_window*                    gwin = Game_window::get_instance();
	Game_map*                       map  = gwin ? gwin->get_map() : nullptr;
	if (!on || !map || table.windows.empty() || w <= 0 || h <= 0) {
		return found;
	}
	const int cx0 = std::clamp(tx / chunk_tiles, 0, c_num_chunks - 1);
	const int cy0 = std::clamp(ty / chunk_tiles, 0, c_num_chunks - 1);
	const int cx1 = std::clamp((tx + w - 1) / chunk_tiles, 0, c_num_chunks - 1);
	const int cy1 = std::clamp((ty + h - 1) / chunk_tiles, 0, c_num_chunks - 1);
	for (int cy = cy0; cy <= cy1; cy++) {
		for (int cx = cx0; cx <= cx1; cx++) {
			Map_chunk* chunk = map->get_chunk_unsafe(cx, cy);
			if (!chunk) {
				continue;
			}
			Nonflat_object_iterator next(chunk);
			while (const Game_object* obj = next.get_next()) {
				const Window_row* row = Window_for(table, obj->get_shapenum(), obj->get_framenum());
				if (!row) {
					continue;
				}
				const Tile_coord t = obj->get_tile();
				if (t.tx < tx || t.ty < ty || t.tx >= tx + w || t.ty >= ty + h) {
					continue;
				}
				Environment_window win;
				win.tx       = t.tx;
				win.ty       = t.ty;
				win.lift     = t.tz;
				win.shape    = obj->get_shapenum();
				win.frame    = obj->get_framenum();
				win.facing   = row->facing;
				win.r        = row->r;
				win.g        = row->g;
				win.b        = row->b;
				win.strength = row->strength;
				found.push_back(win);
			}
		}
	}
	return found;
}

/*
 *  Material classes.
 */
Material Environment::material_of(int shape, int frame) {
	return on ? Material_for(table, shape, frame) : Material::unknown;
}

Material Environment::material_at(int tx, int ty) {
	Game_window* gwin = Game_window::get_instance();
	Game_map*    map  = gwin ? gwin->get_map() : nullptr;
	if (!on || !map || table.materials.empty() || tx < 0 || ty < 0 || tx >= c_num_tiles || ty >= c_num_tiles) {
		return Material::unknown;
	}
	const int cx   = tx / chunk_tiles;
	const int cy   = ty / chunk_tiles;
	int       best = -1;
	Material  top  = Material::unknown;
	// Footprints reach west and north out of their chunk, so the chunks east, south and south-east can cover this tile.
	for (int dy = 0; dy <= 1; dy++) {
		for (int dx = 0; dx <= 1; dx++) {
			Map_chunk* chunk = map->get_chunk_unsafe(Wrap(cx + dx, c_num_chunks), Wrap(cy + dy, c_num_chunks));
			if (!chunk) {
				continue;
			}
			Nonflat_object_iterator next(chunk);
			while (const Game_object* obj = next.get_next()) {
				if (obj->as_actor() || obj->is_egg()) {
					continue;
				}
				const Material m = Material_for(table, obj->get_shapenum(), obj->get_framenum());
				if (m == Material::unknown) {
					continue;
				}
				const Shape_info& info = obj->get_info();
				const Tile_coord  t    = obj->get_tile();
				const int         xt   = info.get_3d_xtiles(obj->get_framenum());
				const int         yt   = info.get_3d_ytiles(obj->get_framenum());
				if (tx > t.tx || tx < t.tx - xt + 1 || ty > t.ty || ty < t.ty - yt + 1) {
					continue;
				}
				const int height = t.tz + info.get_3d_height();
				if (height > best) {
					best = height;
					top  = m;
				}
			}
		}
	}
	if (top != Material::unknown) {
		return top;
	}
	if (Map_chunk* chunk = map->get_chunk_unsafe(cx, cy)) {
		const ShapeID flat = chunk->get_flat(tx % chunk_tiles, ty % chunk_tiles);
		if (flat.get_shapenum() >= 0) {
			return Material_for(table, flat.get_shapenum(), flat.get_framenum());
		}
	}
	return Material::unknown;
}

/*
 *  Weather state.
 */
// The season, day of the year and temperature (seasons.h) go into the weather state while the seasons are on, and leave it
// again when they are turned off. Nothing is computed here: the seasons work these out once per game minute.
static void Add_seasons(Weather_state& state) {
	if (Season_system::wanted()) {
		Season_system::get().fill(state);
	} else if (state.season >= 0) {
		state.season = state.climate_season = state.day_of_year = -1;
		state.temperature                                       = 0.0f;
		state.frozen_north                                      = false;
	}
}

const Weather_state& Environment::weather() {
	Game_window* gwin = Game_window::get_instance();
	if (!on || !gwin || !gwin->get_effects()) {
		Add_seasons(state);    // The seasons do not need the environment grid.
		return state;
	}
	Add_seasons(state);
	const unsigned now = SDL_GetTicks();
	if (weather_started && now - weather_ticks < static_cast<unsigned>(refresh_ms)) {
		return state;
	}
	Shaded_weather_input in;
	gwin->get_effects()->get_shaded_weather(in);
	Weather_input input;
	input.rain          = in.rain;
	input.snow          = in.snow;
	input.fog           = in.fog;
	input.wind          = weather_drop_wind_percent();
	const float seconds = weather_started ? static_cast<float>(now - weather_ticks) / 1000.0f : 0.0f;
	Weather_step(state, input, table.rates, seconds);
	weather_ticks   = now;
	weather_started = true;
	return state;
}

/*
 *  Debug dump: text maps around the Avatar.
 */
std::string Environment::dump(const std::string& label) {
	if (!on) {
		return "environment off";
	}
	Game_window* gwin   = Game_window::get_instance();
	Actor*       avatar = gwin ? gwin->get_main_actor() : nullptr;
	if (!avatar) {
		return "no avatar";
	}
	const bool           have_roof = refresh_roof();
	const Tile_coord     at        = avatar->get_tile();
	constexpr int        half_w    = 36;
	constexpr int        half_h    = 17;
	const int            x0        = at.tx - half_w;
	const int            y0        = at.ty - half_h;
	const Region*        region    = region_at(at.tx, at.ty);
	const Weather_state& ws        = weather();
	std::string          text;
	char                 line[256];
	snprintf(
			line, sizeof(line), "environment dump %s\navatar tile %d,%d lift %d map %d\n", label.c_str(), at.tx, at.ty, at.tz,
			gwin->get_map()->get_num());
	text += line;
	snprintf(line, sizeof(line), "region %s\n", region ? region->name.c_str() : "(none)");
	text += line;
	snprintf(
			line, sizeof(line), "weather snow %.2f wet %.2f wind %d%s%s%s\n", ws.snow, ws.wet, ws.wind,
			ws.raining ? " raining" : "", ws.snowing ? " snowing" : "", ws.fog ? " fog" : "");
	text += line;
	long long                counts[8] = {};
	long long                tiles     = 0;
	std::string              roof_map;
	std::string              soft_map;
	std::string              material_map;
	std::map<int, long long> materials;
	std::map<int, long long> flats;    // Ground shapes in the window, to write a material table from.
	constexpr static char    material_char[] = {'.', 'S', 'M', 'W', 'N', '~', 'g', 'R', 'L', 'G', 'P', 'D', 'I', 'X'};
	static_assert(sizeof(material_char) == static_cast<size_t>(Material::count));
	for (int j = 0; j < 2 * half_h + 1; j++) {
		for (int i = 0; i < 2 * half_w + 1; i++) {
			const int tx = x0 + i;
			const int ty = y0 + j;
			char      c  = '?';
			char      s  = '?';
			char      m  = '?';
			if (tx >= 0 && ty >= 0 && tx < c_num_tiles && ty < c_num_tiles) {
				const uint8_t bits = columns(tx, ty);
				const uint8_t sh   = shelter(tx, ty);
				c                  = (bits & col_roof) ? '#' : (bits & col_ceiling) ? '=' : (bits & col_canopy) ? 't' : '.';
				s                  = (bits & col_shelter) ? '#' : sh > 170 ? '3' : sh > 85 ? '2' : sh > 0 ? '1' : '.';
				const Material cls = material_at(tx, ty);
				m                  = material_char[static_cast<size_t>(cls)];
				tiles++;
				counts[(bits & col_roof) ? 0 : (bits & col_ceiling) ? 1 : (bits & col_canopy) ? 2 : 3]++;
				counts[sh > 0 && !(bits & col_shelter) ? 4 : 7]++;
				materials[static_cast<int>(cls)]++;
				if (Map_chunk* chunk = gwin->get_map()->get_chunk_unsafe(tx / chunk_tiles, ty / chunk_tiles)) {
					const ShapeID flat = chunk->get_flat(tx % chunk_tiles, ty % chunk_tiles);
					flats[(flat.get_shapenum() << 8) | (flat.get_framenum() & 255)]++;
				}
			}
			if (i == half_w && j == half_h) {
				c = s = m = '@';
			}
			roof_map += c;
			soft_map += s;
			material_map += m;
		}
		roof_map += '\n';
		soft_map += '\n';
		material_map += '\n';
	}
	snprintf(
			line, sizeof(line),
			"window tiles %d..%d x %d..%d: %lld tiles; roof %lld ceiling %lld canopy-only %lld open %lld; open tiles in the fade "
			"%lld\n",
			x0, x0 + 2 * half_w, y0, y0 + 2 * half_h, tiles, counts[0], counts[1], counts[2], counts[3], counts[4]);
	text += line;
	snprintf(
			line, sizeof(line),
			"roof map: %s, fade %d tiles, grid generation %d, %lld builds, last build %.3f ms (%dx%d columns)\n",
			have_roof ? "built" : "NO GRID", fade, roof_generation, roof_builds, last_roof_ms, size_x, size_y);
	text += line;
	snprintf(
			line, sizeof(line), "weather drops: roof_map/weather %s, %lld tested, %lld hidden\n", weather_option ? "on" : "off",
			drops_tested, drops_hidden);
	text += line;
	text += "roof map (# roof/floor, = ceiling, t canopy only, . open, @ avatar):\n" + roof_map;
	text += "shelter with fade (# sheltered, 3 2 1 fade strong to weak, . none):\n" + soft_map;
	text += "materials (S stone M mud W wood N snow ~ water g grass R roof L leaves G glass P person D sand I ice X metal . "
			"none):\n"
			+ material_map;
	{
		std::vector<std::pair<long long, int>> order;
		for (const auto& [key, n] : flats) {
			order.emplace_back(n, key);
		}
		std::sort(order.begin(), order.end(), std::greater<>());
		text += "ground shapes in the window (shape:frame count class name), most common first:\n";
		for (size_t i = 0; i < order.size() && i < 12; i++) {
			const int   shape = order[i].second >> 8;
			const int   frame = order[i].second & 255;
			const char* name  = get_item_name(static_cast<unsigned>(shape));
			snprintf(
					line, sizeof(line), "  %d:%d %lld %s %s\n", shape, frame, order[i].first,
					Material_name(material_of(shape, frame)), name ? name : "?");
			text += line;
		}
	}
	text += "material counts:";
	for (const auto& [cls, n] : materials) {
		text += std::string(" ") + Material_name(static_cast<Material>(cls)) + "=" + std::to_string(n);
	}
	text += "\n";
	const auto windows = windows_in(x0, y0, 2 * half_w + 1, 2 * half_h + 1);
	text += "windows in view: " + std::to_string(windows.size()) + "\n";
	for (const auto& w : windows) {
		snprintf(
				line, sizeof(line), "  shape %d frame %d at %d,%d lift %d facing %s colour %d,%d,%d strength %d\n", w.shape,
				w.frame, w.tx, w.ty, w.lift, Facing_name(w.facing), w.r, w.g, w.b, w.strength);
		text += line;
	}
	std::string summary = "env dump " + label + " at " + std::to_string(at.tx) + "," + std::to_string(at.ty)
						  + " roof=" + std::to_string(counts[0]) + " ceiling=" + std::to_string(counts[1])
						  + " canopy=" + std::to_string(counts[2]) + " open=" + std::to_string(counts[3])
						  + " windows=" + std::to_string(windows.size()) + " region=" + (region ? region->name : "(none)");
	if (!dump_dir.empty()) {
		std::ofstream out(dump_dir + "/env-" + label + ".txt");
		out << text;
		// The roof picture: one pixel a tile around the Avatar, scaled 4 times. Sheltered tiles are green, open ones red, and
		// the fade is a blend of the two by its shelter.
		constexpr int              scale = 4;
		const int                  pw    = (2 * half_w + 1) * scale;
		const int                  ph    = (2 * half_h + 1) * scale;
		std::vector<unsigned char> rgb(static_cast<size_t>(pw) * ph * 3, 0);
		for (int j = 0; j < 2 * half_h + 1; j++) {
			for (int i = 0; i < 2 * half_w + 1; i++) {
				const int tx = x0 + i;
				const int ty = y0 + j;
				int       sh = 0;
				if (tx >= 0 && ty >= 0 && tx < c_num_tiles && ty < c_num_tiles) {
					sh = (columns(tx, ty) & col_shelter) ? 255 : shelter(tx, ty);
				}
				const unsigned char red   = static_cast<unsigned char>(255 - sh);
				const unsigned char green = static_cast<unsigned char>(sh);
				for (int dy = 0; dy < scale; dy++) {
					for (int dx = 0; dx < scale; dx++) {
						unsigned char* px = &rgb[(static_cast<size_t>(j * scale + dy) * pw + i * scale + dx) * 3];
						px[0]             = red;
						px[1]             = green;
						px[2]             = (i == half_w && j == half_h) ? 255 : 0;    // The Avatar's tile shows blue.
					}
				}
			}
		}
		Shaded_write_png(dump_dir + "/env-roof-" + label + ".png", pw, ph, false, rgb);
	}
	return summary;
}
