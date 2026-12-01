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
#ifndef MUI_PAPERDOLL_H
#define MUI_PAPERDOLL_H
#include "Paperdoll_gump.h"

#include <string>
#include <vector>
class Actor;

/*
 *  The themed paperdoll (Enhanced and Modern, config/gameplay/paperdoll/style =
 *  themed). It is the paperdoll gump, so the doll, the stats, disk and combat
 *  buttons, the dragging, the two-handed and two-fingered rules, the sounds and
 *  the "no room" refusal are the stock ones, and like it the window is not
 *  modal: the game keeps running behind it when "Pause while windows are open"
 *  is off. Under the doll it adds an equipment panel drawn with the menu theme:
 *  one tile per equipment spot (placed by the paperdoll_slot rows of
 *  gump_info.txt), tiles for the extra ring slots (Actor::extra_ring) and a
 *  strip with the stats the paperdoll_stats rows name. Items are picked up
 *  from, and dropped on, the tiles as on the doll; a dropped item goes to the
 *  closest empty tile, as on the doll.
 *
 *  The gamepad walks the tiles and buttons by focus (pad_action); the focused
 *  tile's name shows in the strip.
 */
class Mui_paperdoll : public Paperdoll_gump {
public:
	// One tile of the equipment panel.
	struct Tile {
		int      spot = -1;    // Equipment spot (Ready_type_Exult), or -1 for an extra ring tile.
		int      ring = -1;    // Extra ring slot index for a ring tile, else -1.
		int      col  = 0;
		int      row  = 0;
		TileRect rect{0, 0, 0, 0};    // Game coordinates.
	};

	// What the gamepad can reach: a tile or a button.
	struct Target {
		std::string id;
		TileRect    rect{0, 0, 0, 0};    // Game coordinates.
	};

	Mui_paperdoll(Container_game_object* cont, int initx, int inity, int shnum);
	~Mui_paperdoll() override;

	// Should the gump manager open this screen for a character? Enhanced or Modern with the
	// "themed" paperdoll style.
	static bool wanted();

	// Gump overrides.
	TileRect     get_rect() const override;
	bool         has_point(int sx, int sy) const override;
	TileRect     get_dirty() override;
	Game_object* find_object(int mx, int my) override;
	bool add(Game_object* obj, int mx = -1, int my = -1, int sx = -1, int sy = -1, bool dont_check = false, bool combine = false)
			override;
	void        remove(Game_object* obj) override;
	TileRect    get_shape_rect(const Game_object* obj) const override;
	void        get_shape_location(const Game_object* obj, int& ox, int& oy) const override;
	void        paint() override;
	void        paint_skin(Gump_skin& skin) override;
	bool        pad_navigable() const override;
	bool        pad_action(Pad_logic::Win_action a) override;
	const char* get_click_name() const override;

	// The tiles as laid out now (game coordinates); empty when the panel is not shown.
	std::vector<Tile> tiles() const;
	// The item a tile shows (also an item that fills several spots), or nullptr.
	Game_object* tile_item(const Tile& tile) const;
	// Is the tile free for an item (nothing in it and nothing that fills it)?
	bool tile_empty(const Tile& tile) const;
	// The name of a tile's spot, "Ring 3" for a ring tile.
	std::string tile_label(const Tile& tile) const;
	// Where the strip's fields stand: "Armour 12   Weight 34/60 ...".
	std::string stats_text() const;

	// Gamepad focus: every tile and button, left to right and top to bottom.
	std::vector<Target> walk_targets() const;
	// Self-test: ids of the targets the four directions do not reach from the first one.
	std::string pad_walk_missing(int& count) const;
	// Move the gamepad focus to a target (tests); false if there is none with that id.
	bool focus_target(const std::string& id);

	const std::string& focused_id() const {
		return focus_id_;
	}

private:
	int                 strip_h_ = 24;    // Game pixels of the stats strip under the tiles.
	std::string         focus_id_;        // The tile or button the gamepad or the last press named.
	mutable std::string caption_;

	// The tile grid under the doll, from the paperdoll_slot rows and the ring slot count.
	std::vector<Tile> layout() const;
	TileRect          side_rect() const;
	TileRect          strip_rect() const;
	TileRect          band_rect() const;
	const Tile*       tile_at(const std::vector<Tile>& all, int mx, int my) const;
	int               nearest_empty(const std::vector<Tile>& all, int mx, int my, Game_object* obj) const;
	int               alias_spot(int spot) const;
	std::string       tile_id(const Tile& tile) const;
	bool              drop_on_tile(const Tile& tile, Game_object* obj, bool combine);
	bool              put_in_pack(Game_object* obj, bool combine);
	void              repose_items();
};

#endif
