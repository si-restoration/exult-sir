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
#ifndef WORLDMAP_H
#define WORLDMAP_H
#include "quests/worldmap_geo.h"
#include "quests/worldmap_places.h"
#include "quests/worldmap_poi.h"
#include "quests/worldmap_store.h"

#include <string>
#include <vector>

/*
 *  The world map's game side (docs/world_map.md). Keeps what the Avatar has
 *  explored (World_store), reads <PATCH>/quest_places.txt, and saves
 *  <GAMEDAT>/worldmap.dat. With config/video/worldmap/enabled off (the
 *  default) every call returns at once: nothing is read, revealed or written,
 *  so saves stay as they were.
 */
class World_map {
public:
	static World_map& get();
	// config/video/worldmap/enabled (cached; refresh_config() re-reads it).
	static bool enabled();
	// Re-read the config. Turning the map on in a running game loads the
	// places and reveals round the Avatar.
	void refresh_config();
	// config/video/worldmap/quest_markers (missing = yes).
	static bool quest_markers_on();
	// Drop everything (new game, restore, world cleared).
	void clear();
	// Read quest_places.txt and worldmap.dat, then reveal round the Avatar.
	// Call when the world and the usecode flags have been read.
	void load();
	// Write <GAMEDAT>/worldmap.dat before a save. Writes only when enabled and
	// something was explored; otherwise removes a stale file.
	void write();
	// The Avatar entered a chunk (Main_actor::switched_chunks): reveal round
	// it and mark the place it is in as visited.
	void on_move(int map, int tx, int ty);

	// Usecode and test operations. Each returns 0 and changes nothing while
	// the map is off. reveal_area: newly revealed chunks. reveal_place: 1 if
	// the place exists (it is marked visited and its area revealed).
	// reveal_quests: chunks revealed round every marker that is showing.
	int reveal_area(int map, int x0, int y0, int x1, int y1);
	int reveal_place(const std::string& name);
	int reveal_quests();
	// Pins at a tile; false when off, full (max_pins) or the index is bad.
	bool                 add_pin(int map, int tx, int ty, const std::string& label);
	bool                 remove_pin(int index);
	constexpr static int max_pins      = 64;
	constexpr static int max_pin_label = 32;
	constexpr static int sight_radius  = 2;    // Chunks revealed round the Avatar.
	constexpr static int quest_radius  = 3;    // Chunks revealed round a marker by reveal_quests.

	// Cheat (Cheats window, World): show all fog lifted and every place as visited, without changing the
	// explored record or the save. Session only; off at start. Does nothing while the map is off.
	void        set_reveal_all(bool on);
	static bool reveal_all();

	const World_store& store() const {
		return explored;
	}

	const World_places& places() const {
		return place_data;
	}

	// The quest followed on the map (empty = none; always empty while the map is off).
	// set_tracked("") stops following. It only stores the id: markers show for the
	// quests the journal's rule allows, so an unknown id highlights nothing.
	const std::string& tracked() const;
	void               set_tracked(const std::string& quest);

	// The quest rows showing now (the journal's rule; all with the show-all
	// cheat; none when quest markers are off).
	std::vector<const Place_row*> markers();

	// The place the tile is in, if any (map 0 only).
	const Region_row* place_at(int map, int tx, int ty) const {
		return place_data.region_at(map, tx, ty);
	}

	// How the world lies on the map picture and which part is the overworld (worldmap_<game>.txt; not valid
	// when the game has none). Chunks outside the overworld are never recorded as explored.
	const World_geo& geo() const {
		return geography;
	}

	// The tile is on the overworld (always true when there is no geography).
	bool overworld(int map, int tx, int ty) const {
		return !geography.valid() || (map == 0 && geography.is_overworld(tx, ty));
	}

	// Where to show a tile that is below ground: the surface tile of the entrance the Avatar used, else the
	// nearest known entrance. False when there is none (the tile is left where it is).
	bool surface_for(int map, int tx, int ty, int& sx, int& sy) const;

	// The points of interest found in the installed game's map 0 (Serpent Gates, towns, shrines, entrances,
	// docks, landmarks), merged with the mod's quest_places.txt. Scanned once when the game is loaded, or read
	// from the cache in worldmap.dat; empty while the map is off, and for a game without a
	// worldmap_poi file. Whether the Avatar has been to one: poi_visited.
	const std::vector<Poi>& pois() const {
		return poi_list;
	}

	bool poi_visited(const Poi& p) const {
		return explored.visited(p.key());
	}

	// The scan: how many times the game's objects were read (the cache makes it once per game), and the
	// milliseconds the last read took. For the self-test.
	int poi_scans() const {
		return scans;
	}

	double poi_scan_ms() const {
		return scan_ms;
	}

	// Redo the scan now and merge again (self-test, and after the mod's rows change).
	void rescan_pois();
	// Rises on every change (for windows that show the map).
	unsigned revision() const {
		return rev;
	}

private:
	World_map() = default;
	World_store  explored;
	World_places place_data;
	World_geo    geography;
	bool         places_loaded = false;
	unsigned     rev           = 0;
	Poi_rules        poi_rules;
	std::vector<Poi> poi_found;    // As the game's data gives them.
	std::vector<Poi> poi_list;     // After the mod's say.
	int              scans   = 0;
	double           scan_ms = 0;
	std::string      geo_stamp;    // Of the worldmap_si.txt text: what is overworld changes what is found.

	std::string poi_stamp() const {
		return poi_rules.stamp() + geo_stamp;
	}

	void         load_poi_rules();
	void         find_pois(const std::string& cache);
	void         merge_pois();
	void         load_places();
	void         load_geo();
	void         reveal_round_avatar();
};
#endif
