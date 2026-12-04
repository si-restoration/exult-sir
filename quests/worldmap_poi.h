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
#ifndef WORLDMAP_POI_H
#define WORLDMAP_POI_H
#include "worldmap_geo.h"
#include "worldmap_places.h"

#include <iosfwd>
#include <string>
#include <string_view>
#include <vector>

/*
 *  Points of interest found in the installed game (docs/world_map.md, "Automatic points of interest").
 *  The game side (worldmap_scan.cc) lists the fixed objects of the overworld as Scan_objects; this file
 *  turns them into POIs by the rules of worldmap_poi_<game>.txt, merges them with the mod's named places
 *  and keeps the cache text. Pure logic: no game or SDL types (rule 12), so it is tested in make check.
 */
// One object of the game's map, as the game side read it.
struct Scan_object {
	int  shape = 0;
	int  frame = 0;
	int  tx = 0, ty = 0, tz = 0;
	bool teleport = false;    // A teleport or intermap egg with a fixed destination.
	int  dest_map = -1;       // Its destination: map (-1 = same) and tile.
	int  dest_x = 0, dest_y = 0;
};

// A point of interest. 'kind' picks the icon, legend entry and filter.
struct Poi {
	Place_kind  kind = Place_kind::poi;
	int         tx = 0, ty = 0;    // Where it is drawn (overworld tile).
	int         radius = 0;        // The Avatar has visited it when within this many tiles.
	std::string name;
	bool        found = true;    // From the game's data (false: named by the mod's quest_places.txt).
	int         count = 1;       // Objects merged into it.
	// The name the player's visits are saved under: kind and tile, stable while the game data is.
	std::string key() const;
};

/*
 *  worldmap_poi_<game>.txt, one rule per line (header of data/si/worldmap_poi_si.txt):
 *    merge N                       POIs of a kind closer than N tiles are one
 *    shape SHAPE FRAME KIND RADIUS | NAME    every object of the shape (FRAME * = any) is a POI
 *    group KIND RADIUS MIN MAX GAP | NAME | SHAPE...   objects of these shapes closer than GAP tiles to each
 *                                  other form a group; a group of MIN to MAX objects (MAX * = no limit) is
 *                                  one POI at its centre
 *    entrance KIND RADIUS | NAME   teleport eggs from the overworld to anywhere that is not overworld
 *    name KIND X Y RADIUS | NAME   the found POI of KIND nearest (X, Y), within RADIUS tiles, is called NAME
 *    apart KIND OTHER N            a POI of KIND within N tiles of one of OTHER is dropped (the teleport egg
 *                                  beside a Serpent Gate is the gate, not a way below ground)
 *  KIND is gate, town, shrine, dungeon, dock or poi. RADIUS: the Avatar has visited the POI when within it.
 */
class Poi_rules {
public:
	struct Shape_rule {
		int         shape  = 0;
		int         frame  = -1;    // -1 = any.
		Place_kind  kind   = Place_kind::poi;
		int         radius = 0;
		std::string name;
	};

	struct Group_rule {
		Place_kind       kind   = Place_kind::town;
		int              radius = 0, min = 1, max = 0, gap = 0;    // max 0 = no limit.
		std::string      name;
		std::vector<int> shapes;
	};

	struct Apart_rule {
		Place_kind kind = Place_kind::dungeon, other = Place_kind::gate;
		int        dist = 0;
	};

	struct Entrance_rule {
		Place_kind  kind   = Place_kind::dungeon;
		int         radius = 0;
		std::string name;
	};

	// Bad lines go to 'errors' as "name:line: message" and are skipped. Returns the rules accepted.
	int parse_text(std::string_view text, const std::string& name, std::vector<std::string>& errors);
	int parse(std::istream& in, const std::string& name, std::vector<std::string>& errors);

	bool empty() const {
		return shape_rules.empty() && group_rules.empty() && entrance_rules.empty();
	}

	void clear();
	int  merge_dist = 8;

	const std::vector<Shape_rule>& shapes() const {
		return shape_rules;
	}

	const std::vector<Group_rule>& groups() const {
		return group_rules;
	}

	const std::vector<Entrance_rule>& entrances() const {
		return entrance_rules;
	}

	const std::vector<Poi_edit>& names() const {
		return name_rules;
	}

	// The game side only needs to read objects of these shapes (and teleport eggs).
	bool wants(int shape) const;

	// A short stamp of the rules text; the cache is thrown away when it changes.
	std::string stamp() const {
		return digest;
	}

	// The POIs these objects make. 'geo' says what is overworld (without a geography every tile is, and
	// entrance rules find nothing). Sorted by kind, then tile, so the result is deterministic.
	std::vector<Poi> find(const std::vector<Scan_object>& objects, const World_geo& geo) const;

private:
	std::vector<Shape_rule>    shape_rules;
	std::vector<Group_rule>    group_rules;
	std::vector<Entrance_rule> entrance_rules;
	std::vector<Poi_edit>      name_rules;
	std::vector<Apart_rule>    apart_rules;
	std::string                digest;
};

// A short hash of a text (16 hex digits), for cache stamps.
std::string text_stamp(std::string_view text);
// The kind named by 'word' as the rules file writes it; false when it is not one.
bool poi_kind_from_word(std::string_view word, Place_kind& kind);
// The word for the kind (gate, town, ...).
const char* poi_kind_word(Place_kind kind);
// Give the POIs the names of 'edits' (each name row names the nearest POI within its radius) and drop the ones a
// hide row covers.
void apply_poi_edits(std::vector<Poi>& pois, const std::vector<Poi_edit>& edits);
/*
 *  The mod's say: a found POI is dropped when a named region of quest_places.txt holds its tile (or lies within
 *  'poi_near_region' tiles of it) and is of the same kind, or the POI is a town (the mod's region stands for the
 *  town); poi hide and poi name rows (World_places::poi_edits) then apply. Mod regions are never touched.
 */
constexpr int    poi_near_region = 12;
std::vector<Poi> merge_with_places(std::vector<Poi> found, const World_places& places);
/*
 *  The cache: "worldmap_pois 1 STAMP COUNT", then "poi KIND TX TY RADIUS COUNT NAME" per POI. Written once
 *  per game (in worldmap.dat after the explored part) and read back unless the stamp differs.
 */
std::string poi_cache_text(const std::string& stamp, const std::vector<Poi>& pois);
// False when the text is not a cache for this stamp (nothing is changed then).
bool poi_cache_read(std::string_view text, const std::string& stamp, std::vector<Poi>& pois);
#endif
