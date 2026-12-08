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

#ifndef MUI_ROUTER_H
#define MUI_ROUTER_H

#include <string>
class Text_gump;

/*
 *  The only switch between the classic gumps and the themed menus. Each
 *  open_* function returns false when the classic screen should be used
 *  (menu style "classic", which is the default, no game loaded, or the
 *  theme cannot be loaded), so callers keep their classic code path as is.
 */
namespace Mui {
	// config/gameplay/menu_style: classic|ultima|modern|<mod theme>.
	std::string menu_style();
	// config/gameplay/menu_scale: size of the themed menus in percent of
	// their normal size (50-200, default 100).
	int menu_scale();
	// config/gameplay/menu_opacity: background and frame of the themed
	// windows in percent (60-100 in steps of 5; default_pct when unset).
	int  menu_opacity(int default_pct = 100);
	// The style of one window: config/gameplay/window_style/<window> (follow, classic, ultima, modern; default
	// follow), else the menu style. window is one of: options, cheats, gamemenu, journey, journal, books,
	// worldmap, inventory, shortcutbar. The conversation has its own key (dialogue_style).
	std::string window_style(const char* window);
	// themed() is the menu style, themed("options") that window's style.
	bool themed(const char* window = nullptr);
	bool open_game_menu();
	bool open_options(const char* tab = nullptr);
	// restored (if given) is set when a game was loaded there.
	// mode: 0 both (Save / Load), 1 only saving, 2 only loading.
	bool open_journey_log(bool* restored = nullptr, int mode = 0);
	// The Quest Journal. False in the classic style or when no quest file
	// is loaded (Quest_log::available()), so the caller can say why.
	bool open_quest_journal();
	// Books and scrolls: true in Enhanced and Modern with config/gameplay/books/style set to "themed"
	// (default "classic"). The Classic menu style ignores the option. docs/readable_books.md.
	bool books_themed();
	// Read a themed Text_gump in the reading window until it is closed (modal). False if it is not themed.
	bool read_book(Text_gump* book);
	// The world map (docs/world_map.md). False when config/video/worldmap/enabled
	// is off or no game is loaded, so the caller keeps its stock action. Opens
	// in every menu style; Classic uses the Modern theme, as the game doctor does.
	bool open_world_map();
	bool open_cheats();
	// The cheat window on a game doctor section (e.g. "doctor_checkup") in
	// any menu style; classic uses the Modern theme. Needs cheats on.
	bool open_doctor(const char* section);
	// Cycle classic -> ultima -> modern -> classic and save it.
	std::string cycle_menu_style();
}    // namespace Mui

#endif
