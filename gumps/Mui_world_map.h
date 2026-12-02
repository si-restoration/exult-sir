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
#ifndef MUI_WORLD_MAP_H
#define MUI_WORLD_MAP_H
#include "Mui_window.h"
#include "Mui_world_icons.h"

#include <string>
#include <vector>
class World_map_view;

/*
 *  The world map window (docs/world_map.md): the game's map picture with
 *  the unexplored land fogged, the places the Avatar has visited, the quest
 *  markers the journal's rule allows, the player's pins and the Avatar. A
 *  list at the side names everything drawn. All data comes from World_map
 *  (worldmap.h); the window keeps no game state of its own.
 */
class Mui_world_map_window : public Mui_window {
public:
	// One thing on the map, as listed at the side.
	struct Item {
		enum class Kind {
			place,
			quest,
			pin
		};
		Kind        kind = Kind::place;
		std::string label;    // As listed.
		std::string role;     // Quest rows: giver, target, step, region.
		int         tx = 0, ty = 0;
		int         pin_index = -1;       // Pins: index in World_store::pins().
		bool        area      = false;    // A quest row placed at a region centre.
		Map_icon    icon      = Map_icon::place;    // Its glyph.
	};

	Mui_world_map_window();
	~Mui_world_map_window() override;
	bool key_down(SDL_Keycode chr, SDL_Keycode unicode) override;

	const std::vector<Item>& items() const {
		return all;
	}

	int selected_index() const {
		return selected;
	}

	void select(int index);

	// The view: zoom 1 shows the whole island; more zooms in. ox, oy is the top left in picture pixels.
	struct Camera {
		int zoom = 1;
		int ox = 0, oy = 0;
	};

	Camera               cam;
	constexpr static int max_zoom = 8;
	// For the self-test: the map view's rectangle, and whether a terrain picture is loaded.
	const TileRect& view_rect() const;
	bool            has_terrain() const;
	// Self-test: the composed fog image (soft, 3x) and the picture size; see run_command "expect-map-fog".
	bool fog_check(std::string& got);

	// The map being shown and its picture (8-bit, cheat map layout).
	int map_num() const {
		return mapnum;
	}

	// Self-test commands (Mui_selftest calls this first); false if not ours.
	static bool run_command(const std::string& cmd, const std::string& rest, Mui_window* win);

protected:
	void        build(Mui_box& body) override;
	void        build_footer(Mui_box& footer) override;
	std::string default_help() const override;
	void        preferred_size(float& w, float& h) const override;

	bool fills_display() const override {
		return true;
	}

private:
	std::vector<Item> all;
	int               selected = -1;
	int               mapnum   = 0;
	World_map_view*   view     = nullptr;
	void              load_items();
	void              ask_pin();
	void              ask_remove();
	void              refresh(const std::string& focus_id);
};
#endif
