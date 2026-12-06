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
#ifndef MUI_ITEM_TIP_H
#define MUI_ITEM_TIP_H
#include <string>
#include <vector>
class Game_object;

/*
 *  The rich item tooltip (docs/rich_tooltips.md): after the pointer rests on an item, a creature or a book in the
 *  world or in a window for a moment, a small themed box shows its name, weight, damage or armour and, when the
 *  codex has one, a line of lore. It is opt-in (config/gameplay/tooltips/enabled, Enhanced and Modern only) and
 *  with it off nothing here runs. The tip is a small layer of its own that exists only while it shows, built on
 *  the event that shows it. No per-frame work: motion records a position and a due time, and the main loop's
 *  existing timer check shows the tip once.
 */
namespace Item_tip {
	// Read config/gameplay/tooltips/enabled and .../delay (milliseconds, default 400). The result is cached.
	void refresh_config();
	// On, the style is Enhanced or Modern, and the game is running.
	bool enabled();
	// The pointer moved: (gx, gy) in game pixels, (dx, dy) in display pixels. Hides a tip that is showing and
	// starts the wait for the next one.
	void on_motion(int gx, int gy, int dx, int dy);
	// A click, a key or a window opening: hide the tip and cancel the wait.
	void hide();
	// Called from the main loop with SDL's tick count; shows the tip when its time has come.
	void poll(unsigned ticks);
	// The tip's lines for the item or creature at a game point, empty when there is none or the option is off.
	std::vector<std::string> lines_at(int gx, int gy);
	// The same for an object the caller already has (the option must be on).
	std::vector<std::string> lines_for_object(Game_object* obj);
	// Test driver: show the tip for a point at once, and whether a tip layer is showing now.
	bool show_now(int gx, int gy, int dx, int dy);
	bool show_object_now(Game_object* obj, int dx, int dy);
	bool visible();
	// The text of the tip showing, one line per row, or "" when none shows.
	std::string shown_text();
}    // namespace Item_tip
#endif
