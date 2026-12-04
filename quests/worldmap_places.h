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
#ifndef WORLDMAP_PLACES_H
#define WORLDMAP_PLACES_H
#include "quest_defs.h"
#include "quest_expr.h"
#include "quest_state.h"

#include <iosfwd>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

// When a place row shows.
enum class Place_stage {
	known,      // From the moment the quest is known.
	started,    // Once the quest is started.
	step        // While step 'step_no' (1-based) is the current step.
};

// One marker row of quest_places.txt.
struct Place_row {
	std::string                       quest;
	Place_stage                       stage   = Place_stage::known;
	int                               step_no = 0;
	std::string                       role;    // giver, target, step or region.
	int                               x = 0, y = 0, z = 0, map = 0;
	std::string                       fix;    // exact, npc or region.
	std::string                       label;
	std::string                       source;
	std::shared_ptr<const Quest_expr> hide_when;    // null = never hidden.
	int                               line = 0;
};

// What a named area is, for its icon. Absent or unknown in the file means place.
enum class Place_kind {
	place,
	town,
	dungeon,
	shrine,
	poi,
	gate,    // A Serpent Gate.
	dock
};
// The kind named by 'word' (case-insensitive); place for anything else.
Place_kind place_kind_from_word(std::string_view word);

// A named area (a point of interest): shown once the Avatar has been inside.
struct Region_row {
	std::string name;
	int         x0 = 0, y0 = 0, x1 = 0, y1 = 0;    // Tile rectangle, corners included.
	int         cx = 0, cy = 0;                    // Centre, where the name is drawn.
	std::string source;
	Place_kind  kind = Place_kind::place;    // Optional last field of the row.
	int         line = 0;
};

// What the mod says about a point of interest found in the game's data (a `poi` row): hide the ones within
// 'radius' tiles of (x, y), or give the nearest one within 'radius' a name (and a kind when 'kind' is set).
struct Poi_edit {
	bool        hide = false;
	int         x = 0, y = 0, radius = 0;
	std::string name;
	bool        has_kind  = false;    // Name rows: give the POI this kind.
	bool        only_kind = false;    // Name rows: name only a POI of 'kind' (the engine's rules file).
	Place_kind  kind      = Place_kind::poi;
	int         line      = 0;
};

// A person or place the data could not place. Kept and listed, never drawn.
struct Unplaced_row {
	std::string quest;
	std::string what;
	std::string why;
};

/*
 *  quest_places.txt: where each quest's people and places are. Format in the
 *  header of the file. Pure logic: no game or SDL types.
 */
class World_places {
public:
	// Parse text. A bad line is appended to 'errors' as "name:line: message"
	// and skipped; the rest load. Returns the number of rows accepted.
	int parse(std::istream& in, const std::string& name, std::vector<std::string>& errors);
	int parse_text(std::string_view text, const std::string& name, std::vector<std::string>& errors);

	const std::vector<Place_row>& rows() const {
		return place_rows;
	}

	const std::vector<Region_row>& regions() const {
		return region_rows;
	}

	const std::vector<Unplaced_row>& unplaced() const {
		return unplaced_rows;
	}

	const std::vector<Poi_edit>& poi_edits() const {
		return edit_rows;
	}

	bool empty() const {
		return place_rows.empty() && region_rows.empty();
	}

	void clear() {
		place_rows.clear();
		region_rows.clear();
		unplaced_rows.clear();
		edit_rows.clear();
	}

	// The first region on map 0 whose rectangle holds the tile, or null.
	const Region_row* region_at(int map, int tx, int ty) const;
	const Region_row* find_region(std::string_view name) const;

private:
	std::vector<Place_row>    place_rows;
	std::vector<Region_row>   region_rows;
	std::vector<Unplaced_row> unplaced_rows;
	std::vector<Poi_edit>     edit_rows;
};

/*
 *  The rows that show now. A row shows when: 'show_all'; or its quest is in
 *  'defs', its status is known or started (never completed or failed), its
 *  STAGE holds and its HIDE_WHEN is absent or false. Rows of a quest that
 *  'defs' does not have never show (unless show_all).
 */
std::vector<const Place_row*> visible_markers(
		const World_places& places, const Quest_defs& defs, const Quest_state& state, Quest_world& world, bool show_all);
#endif
