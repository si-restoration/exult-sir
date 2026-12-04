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

#include <cmath>
#include <string>
#include <vector>
class Actor;

/*
 *  The themed paperdoll (Enhanced and Modern, config/gameplay/paperdoll/style =
 *  themed). It is still the paperdoll gump, so the doll's items, the stats,
 *  disk and combat buttons, the dragging, the two-handed and two-fingered
 *  rules, the sounds and the "no room" refusal are the stock ones, and like it
 *  the window is not modal: the game keeps running behind it when "Pause while
 *  windows are open" is off. What is new is the picture. The window is laid out
 *  and drawn at display resolution (like the party inventory), sized from the
 *  display so it stays compact and in proportion from 320x200 to an ultrawide:
 *  the game's own doll (every body, head and worn item, at an integer multiple
 *  so the pixel art stays sharp) on a plate with a floor shadow, a soft glow and
 *  a rim light; a recessed tile with corner brackets for every equipment spot
 *  (the paperdoll_slot rows of gump_info.txt, set 5) with a pictogram when it is
 *  empty (code-drawn, or the gumps.vga shapes of paperdoll_glyph); tiles for the
 *  extra ring slots (Actor::extra_ring); and a side panel with health and mana
 *  bars and the stats paperdoll_stats names. The plate and frames fade with the
 *  Menu opacity setting; the doll, item art and text stay solid. The window is
 *  dragged like any gump and its place is saved for each display size
 *  (config/gameplay/paperdoll/pos_<W>x<H>).
 *
 *  The gamepad walks the tiles and buttons by focus (pad_action); the focused
 *  tile's name shows on the plate.
 */
class Mui_paperdoll : public Paperdoll_gump {
public:
	// One tile of the equipment grid.
	struct Tile {
		int      spot = -1;    // Equipment spot (Ready_type_Exult), or -1 for an extra ring tile.
		int      alt  = -1;    // A second spot that shares the tile (back_shield with back_2h), or -1.
		int      ring = -1;    // Extra ring slot index for a ring tile, else -1.
		int      col  = 0;
		int      row  = 0;
		TileRect rect{0, 0, 0, 0};     // Game coordinates.
		TileRect srect{0, 0, 0, 0};    // Window pixels (display resolution, from the window's top left).
	};

	// What the gamepad can reach: a tile or a button.
	struct Target {
		std::string id;
		TileRect    rect{0, 0, 0, 0};    // Game coordinates.
	};

	// The window's geometry in display pixels from its top left, from the display size and the theme.
	struct Plan {
		std::shared_ptr<const Mui_theme> theme;
		float                            ps      = 1;    // Scale of the geometry.
		float                            ts      = 1;    // Scale of the text (never below the smallest readable size).
		int                              stats_w = 0;
		int                              w = 0, h = 0, fb = 0, pad = 0, tile = 0, gap = 0, pitch = 0, title_h = 0, panel_gap = 0;
		TileRect                         plate{0, 0, 0, 0};
		TileRect                         stats{0, 0, 0, 0};
		int                              body_x = 0;
		int                              body_y = 0;

		int px(float ref) const {
			return ref <= 0 ? 0 : std::max(1, int(std::lround(ref * ps)));
		}

		TileRect cell(int c, int r) const {
			return TileRect(body_x + c * pitch, body_y + r * pitch, tile, tile);
		}
	};

	// A stock button's icon tile at the foot of the stats panel.
	struct Button_tile {
		std::string  id;
		Gump_button* btn = nullptr;
		TileRect     rect{0, 0, 0, 0};     // Game coordinates.
		TileRect     srect{0, 0, 0, 0};    // Window pixels.
	};

	Mui_paperdoll(Container_game_object* cont, int initx, int inity, int shnum);
	~Mui_paperdoll() override;
	// Should the gump manager open this screen for a character? Enhanced or Modern with the
	// "themed" paperdoll style.
	static bool wanted();
	// Gump overrides.
	TileRect     get_rect() const override;
	Gump_button* on_button(int mx, int my) override;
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
	void        update_gump() override;
	bool        pad_navigable() const override;
	bool        pad_action(Pad_logic::Win_action a) override;
	const char* get_click_name() const override;
	// The geometry now in force; false when there is no theme.
	bool                     plan(Plan& out) const;
	std::vector<Button_tile> button_tiles() const;
	// The tiles as laid out now (game coordinates); empty when there is no theme.
	std::vector<Tile> tiles() const;
	// The item a tile shows (also an item that fills several spots), or nullptr.
	Game_object* tile_item(const Tile& tile) const;
	// Is the tile free for an item (nothing in it and nothing that fills it)?
	bool tile_empty(const Tile& tile) const;
	// The name of a tile's spot, "Ring 3" for a ring tile.
	std::string tile_label(const Tile& tile) const;
	// Where the stats stand: "Armour 12   Weight 34/60 ...".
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

	// The window's top left on the display, and the saved place for this display size.
	bool        display_pos(int& px, int& py) const;
	std::string position_key() const;
	bool        saved_position(int& px, int& py) const;
	// Move the window by display pixels as a drag would, keep it on the display, and save the place.
	void move_by_display(int dx, int dy);

	// The doll's size multiple and where its art stands on the plate, as last drawn (tests).
	int doll_scale() const {
		return doll_k_;
	}

	int doll_x() const {
		return doll_ox_;
	}

	int doll_y() const {
		return doll_oy_;
	}

	// The picture of a spot (or Paperdoll_glyph::plate or ring) comes from a gumps.vga shape (the player's art).
	static bool glyph_from_shape(int spot);

private:
	std::string         focus_id_;    // The tile or button the gamepad or the last press named.
	mutable std::string caption_;
	// The doll as last drawn: its scale and where its scratch picture's (0, 0) stands (window pixels).
	int  doll_k_    = 0;
	int  doll_ox_   = 0;
	int  doll_oy_   = 0;
	bool drag_seen_ = false;
	// The tile grid, from the paperdoll_slot rows (set 5) and the ring slot count.
	std::vector<Tile> layout() const;
	float             game_scale() const;
	TileRect          to_game_rect(const TileRect& rel) const;
	const Tile*       tile_at(const std::vector<Tile>& all, int mx, int my) const;
	int               nearest_empty(const std::vector<Tile>& all, int mx, int my, Game_object* obj) const;
	int               spot_for(const Tile& tile, Game_object* obj) const;
	int               alias_spot(int spot) const;
	std::string       tile_id(const Tile& tile) const;
	bool              drop_on_tile(const Tile& tile, Game_object* obj, bool combine);
	bool              put_in_pack(Game_object* obj, bool combine);
	void              repose_items();
	void              place_buttons();
	void              initial_position();
	void              keep_on_screen();
	void              save_position() const;
	bool              doll_point(int mx, int my, int& sx, int& sy) const;
};
#endif
