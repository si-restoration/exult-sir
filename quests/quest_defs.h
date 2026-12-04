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
#ifndef QUEST_DEFS_H
#define QUEST_DEFS_H
#include "quest_expr.h"

#include <iosfwd>
#include <memory>
#include <string>
#include <string_view>
#include <vector>
/*
 *  Quest states, in rising order. 'unknown' means the Avatar has not heard of
 *  the quest; completed and failed are terminal.
 */
enum class Quest_status {
	unknown   = 0,
	known     = 1,
	started   = 2,
	completed = 3,
	failed    = 4
};
// Name used in the questlog.txt save file.
const char* quest_status_name(Quest_status s);
bool        quest_status_from_name(std::string_view name, Quest_status& out);

inline bool quest_status_terminal(Quest_status s) {
	return s == Quest_status::completed || s == Quest_status::failed;
}

struct Quest_step {
	std::shared_ptr<const Quest_expr> when;
	std::string                       text;
};

/*
 *  One quest from quests.txt. Conditions that are null were not given.
 */
struct Quest_def {
	std::string                       id;
	std::string                       title;
	int                               giver = -1;      // NPC number, -1 = none.
	std::string                       region;          // Empty = "Elsewhere" for the window.
	bool                              main = false;    // "kind: main": part of the main quest (missing = side quest).
	std::shared_ptr<const Quest_expr> heard;           // null = known from the start.
	std::shared_ptr<const Quest_expr> started;
	std::shared_ptr<const Quest_expr> completed;
	std::shared_ptr<const Quest_expr> failed;
	std::string                       text_known;
	std::string                       text_started;
	std::string                       text_completed;
	std::string                       text_failed;
	std::vector<Quest_step>           steps;
	std::string                       final_completed;
	std::string                       final_failed;
	int                               line = 0;    // Line of the "quest" keyword.
	// Description for a state, with the fallback chain
	// failed/completed -> started -> known. Empty for 'unknown'.
	const std::string& text_for(Quest_status s) const;
	// Index of the current step (the last one whose expression is true), or -1.
	int current_step(Quest_world& world) const;
};

/*
 *  All quests of a file, in file order. A block whose id was seen before
 *  replaces the earlier one in place.
 */
class Quest_defs {
public:
	const std::vector<Quest_def>& quests() const {
		return list;
	}

	const Quest_def* find(std::string_view id) const;
	// Parse text. Each problem is appended to 'errors' as "name:line: message";
	// a bad quest is skipped, the rest are kept. Returns the number of quests
	// added or replaced.
	int parse(std::istream& in, const std::string& name, std::vector<std::string>& errors);
	int parse_text(std::string_view text, const std::string& name, std::vector<std::string>& errors);

	void clear() {
		list.clear();
	}

private:
	std::vector<Quest_def> list;
};
#endif
