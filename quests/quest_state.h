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
#ifndef QUEST_STATE_H
#define QUEST_STATE_H
#include "quest_defs.h"
#include <iosfwd>
#include <string>
#include <string_view>
#include <vector>
// What the log remembers about one quest.
struct Quest_entry {
	std::string  id;
	Quest_status state = Quest_status::unknown;
	int          day   = -1;    // Game day of the last change, -1 = not known.
	unsigned     seq   = 0;     // Rises on every change, anywhere in the log.
};
/*
 *  The monotone state of every quest. A quest only moves up:
 *  unknown < known < started < completed | failed. The first terminal state
 *  reached is kept. Live conditions are inputs only, so a flag the game
 *  clears later does not take a quest back.
 *  Pure logic: no game or window types.
 */
class Quest_state {
public:
	// Evaluate every quest in 'defs' against 'world'. 'day' is stored for each
	// change (-1 = unknown). Returns the number of quests that changed.
	int                evaluate(const Quest_defs& defs, Quest_world& world, int day);
	const Quest_entry* find(std::string_view id) const;
	// Status of a quest (unknown if the log has no entry).
	Quest_status                    status(std::string_view id) const;
	const std::vector<Quest_entry>& entries() const {
		return list;
	}
	unsigned last_seq() const {
		return counter;
	}
	void clear() {
		list.clear();
		counter = 0;
	}
	// Save file: one line per quest, "id|state|day|seq". Entries whose id is not
	// in the current defs are kept and written back unchanged.
	void        write(std::ostream& out) const;
	std::string to_text() const;
	// Replace the log with the file's content. Blank lines and lines starting
	// with '#' are ignored. Bad lines are skipped; each is
	// reported in 'errors' if given. Returns the number of entries read.
	int read(std::istream& in, std::vector<std::string>* errors = nullptr);
	int read_text(std::string_view text, std::vector<std::string>* errors = nullptr);

private:
	Quest_entry&             entry_for(std::string_view id);
	std::vector<Quest_entry> list;
	unsigned                 counter = 0;
};
#endif
