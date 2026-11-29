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
Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA  02110-1301, USA.
*/
#ifndef VALUABLES_PURSE_H
#define VALUABLES_PURSE_H

#include <string>
#include <vector>

class Actor;
class Container_game_object;
class Game_object;

/*
 *  The valuables purse (Edition only). A mod's <PATCH>/valuables_purse.txt names the
 *  shape of a purse. While the party holds one, valuables a player picks up or usecode
 *  gives (coins, gems ...) go into it. With no file, or no purse in the party, every
 *  function here does nothing and the stock paths run.
 *
 *  File format (same layout as item_categories.txt):
 *    %%section purse
 *    :SHAPE/FRAME        # FRAME may be *
 *    %%endsection
 *    %%section accept
 *    :valuables          # tab names of item_categories.txt; missing section: valuables
 *    %%endsection
 */
namespace Valuables_purse {
	/*
	 *  The pure part: no game types, so the unit test links without the engine.
	 */
	struct Rule {
		int shape = 0;
		int frame = -1;    // -1: every frame.
	};

	struct Config {
		std::vector<Rule>        purses;
		std::vector<std::string> accept;    // Lower case tab keys.

		bool enabled() const {
			return !purses.empty();
		}

		bool is_purse(int shape, int frame) const;
		bool accepts(const std::string& tab_key) const;
	};

	Config parse(const std::string& text);

	// What store() knows about an object, for the decision alone.
	struct Candidate {
		bool enabled      = false;    // A data file with a purse row is loaded.
		bool is_actor     = false;
		bool is_container = false;
		bool is_purse     = false;
		bool member_ok    = false;    // The Avatar or a party member.
		bool accepted     = false;    // Its tab is in the accept list.
		bool has_purse    = false;    // The party holds a purse.
	};

	bool should_store(const Candidate& c);

#ifndef VALUABLES_PURSE_TEST
	// Read <PATCH>/valuables_purse.txt for the current game and mod when it changes.
	bool enabled();
	// The self-test points the table at a file ("" none, nullptr the real <PATCH> file).
	void set_patch_override(const char* path);

	bool is_purse(const Game_object* obj);
	// The first purse the Avatar, then each party member, holds (a purse in a backpack counts).
	Container_game_object* find_purse(Actor* member);
	// Put a loose valuable into the party's purse. True if the purse took all of obj (obj may
	// be deleted if combined). False: the stock path must run.
	bool store(Actor* member, Game_object* obj, bool combine);
	// Add `delta` of a shape to the purse first. Returns what is left to add by the stock path.
	int add_quantity(Actor* member, int delta, int shapenum, int qual, int framenum, bool dontcreate, bool temporary);
	// The number of pieces in a purse (not a value: the currencies differ).
	int total_in(Container_game_object* purse);
#endif
}    // namespace Valuables_purse

#endif
