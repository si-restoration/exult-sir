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
#ifndef WORLDMAP_STORE_H
#define WORLDMAP_STORE_H
#include <cstdint>
#include <functional>
#include <iosfwd>
#include <map>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

// A pin the player dropped on the world map.
struct World_pin {
	int         map = 0;
	int         tx  = 0;
	int         ty  = 0;
	std::string label;
};

/*
 *  What the player has explored: one bit per chunk (192x192 per map), the
 *  names of visited places and the player's pins. Pure data: no game or SDL
 *  types, so the minimap can read it later.
 */
class World_store {
public:
	constexpr static int chunks_per_side = 192;
	constexpr static int tiles_per_chunk = 16;
	constexpr static int tiles_per_side  = chunks_per_side * tiles_per_chunk;    // 3072
	constexpr static int grid_bytes      = chunks_per_side * chunks_per_side / 8;

	// Reveal the chunks within 'radius' chunks of (cx, cy), as a rounded disc.
	// Returns the number of newly revealed chunks.
	int reveal_disc(int map, int cx, int cy, int radius);
	// Reveal every chunk touched by the tile rectangle (corners in any order,
	// clamped to the map). Returns the number of newly revealed chunks.
	int reveal_rect_tiles(int map, int x0, int y0, int x1, int y1);
	// True for every chunk of the map (in range) while show_all is on.
	bool revealed(int map, int cx, int cy) const;
	int  revealed_count(int map) const;

	// Visited places, by name.
	bool visit_place(const std::string& name);    // True if newly visited.

	bool visited(const std::string& name) const {
		return show_all_on || places.count(name) != 0;
	}

	const std::set<std::string>& visited_places() const {
		return places;
	}

	// Pins. add_pin returns the new index.
	int  add_pin(int map, int tx, int ty, const std::string& label);
	bool remove_pin(int index);

	const std::vector<World_pin>& pins() const {
		return pin_list;
	}

	// The quest the player follows on the map (a quest id; empty = none). Saved
	// as one "track ID" line, only while set.
	const std::string& tracked_quest() const {
		return track;
	}

	void set_tracked(const std::string& id);

	// The last overworld tile the Avatar stood on before going below ground (-1 = unknown). Saved as one
	// "surface X Y" line, only while set.
	void set_surface(int tx, int ty) {
		surface_x = tx;
		surface_y = ty;
	}

	bool surface(int& tx, int& ty) const {
		tx = surface_x;
		ty = surface_y;
		return surface_x >= 0;
	}

	// Chunks the filter refuses are never recorded (map, cx, cy). Not saved; clear() keeps it. Null = all allowed.
	void set_filter(std::function<bool(int, int, int)> f) {
		filter = std::move(f);
	}

	// Show every chunk as revealed and every place as visited, without recording it. Not saved; clear() keeps it
	// (a session setting, like the filter). write(), visited_places() and revealed_count() still tell what was explored.
	void set_show_all(bool on) {
		show_all_on = on;
	}

	bool show_all() const {
		return show_all_on;
	}

	// Nothing revealed, visited, pinned or tracked.
	bool empty() const;
	void clear();

	// Save text: "worldmap 1", then "map N <hex grid>" for each map with a
	// revealed chunk, "place NAME", "pin MAP TX TY LABEL", and "track ID" when a quest is tracked. Deterministic.
	void        write(std::ostream& out) const;
	std::string to_text() const;
	// Replace the content. Unknown or bad lines are skipped and reported in
	// 'errors' if given. Returns the number of lines accepted.
	int read(std::istream& in, std::vector<std::string>* errors = nullptr);
	int read_text(std::string_view text, std::vector<std::string>* errors = nullptr);

private:
	std::map<int, std::vector<uint8_t>> grids;    // Only maps with a revealed chunk.
	std::set<std::string>               places;
	std::vector<World_pin>              pin_list;
	std::string                         track;
	int                                 surface_x = -1, surface_y = -1;
	std::function<bool(int, int, int)>  filter;
	bool                                show_all_on = false;
	bool                                set_cell(int map, int cx, int cy);
};

/*
 *  The per-pixel pass: copy the backdrop (w x h, 8-bit indexed) into 'out' and
 *  paint 'fog_index' over every pixel that belongs to an unrevealed chunk.
 *  The picture maps the world as the cheat map does: pixel x covers the tile
 *  (x - border) * tiles_per_side / (w - 2 * border). Pixels in the border take
 *  the nearest chunk. A null backdrop gives index 0 for revealed pixels.
 *  With 'veil', every other fogged pixel (a checkerboard) keeps the backdrop,
 *  so the land shows dimly through the fog and the explored part stands out.
 */
void compose_fog(
		const uint8_t* backdrop, int w, int h, int border, const World_store& store, int map, uint8_t fog_index,
		std::vector<uint8_t>& out, bool veil = false);
#endif
