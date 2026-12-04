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
#ifndef QUEST_HINTS_H
#define QUEST_HINTS_H
#include "quest_defs.h"

#include <istream>
#include <string>
#include <string_view>
#include <vector>

/*
 *  Hints for the Quest Journal, read from <PATCH>/quest_hints.txt (a separate
 *  file, so an engine without hints still loads quests.txt unchanged).
 *
 *      reveal: 1 3                       (optional, accepted and ignored: the
 *                                         earlier day gate; the player reveals
 *                                         each hint by hand now)
 *      hints hawk_tales
 *        hint: started/nudge     => Hawk likes company.
 *        hint: step:2/direction  => His next tale comes on a later visit.
 *        + a continuation line, as in quests.txt
 *
 *  A stage is 'known', 'started' (no step true yet) or 'step:N' (the Nth step
 *  line of the quest is the current one, as Quest_def::current_step counts).
 *  A tier is 'nudge' (Hint 1), 'direction' (Hint 2) or 'answer' (Solution).
 *  No new condition syntax: the stage follows the conditions already in
 *  quests.txt.
 *  Pure logic: no game or window types.
 */
class Quest_hints {
public:
	enum Tier {
		nudge     = 0,
		direction = 1,
		answer    = 2,
		tier_total
	};

	// Parse text. Each problem is appended to 'errors' as "name:line: message"
	// and only the bad hint (or block) is skipped. Returns the hints kept.
	int  parse(std::istream& in, const std::string& name, std::vector<std::string>& errors);
	int  parse_text(std::string_view text, const std::string& name, std::vector<std::string>& errors);
	void clear();

	bool empty() const {
		return blocks.empty();
	}

	// True if the file has a block for this quest.
	bool has(std::string_view id) const;
	// The stage a quest is in, as a rank: 0 known, 1 started, 1+N step:N;
	// -1 when it has no hints (not known or started, e.g. completed).
	static int stage_rank(Quest_status status, int cur_step);
	// The text of one tier at a stage, or null. 'cur_step' is
	// Quest_def::current_step (-1 = none). A stage with no text for the tier
	// falls back to the nearest earlier stage that has one.
	const std::string* pick(std::string_view id, Quest_status status, int cur_step, int tier) const;

private:
	struct Hint {
		int         rank = 0;    // 0 known, 1 started, 1+N step:N.
		int         tier = 0;
		std::string text;
	};

	struct Block {
		std::string       id;
		std::vector<Hint> hints;
	};

	std::vector<Block> blocks;
};

/*
 *  Which hints the player has revealed: per quest, stage rank and tier. Saved
 *  in <GAMEDAT>/qhints.txt, one line "id|rank|mask" (bit 0 = Hint 1, bit 1 =
 *  Hint 2, bit 2 = Solution), written only when something was revealed. A new
 *  stage has a new rank, so its hints start hidden.
 *  Pure logic: no game or window types.
 */
class Quest_hint_reveals {
public:
	bool revealed(std::string_view id, int rank, int tier) const;
	// Mark a hint revealed. Returns false if it was already.
	bool reveal(std::string_view id, int rank, int tier);

	bool empty() const {
		return list.empty();
	}

	void clear() {
		list.clear();
	}

	void write(std::ostream& out) const;
	// Replace the set with the file's content. Blank and '#' lines are ignored;
	// bad lines are skipped and reported in 'errors' if given.
	int read(std::istream& in, std::vector<std::string>* errors = nullptr);
	int read_text(std::string_view text, std::vector<std::string>* errors = nullptr);

private:
	struct Entry {
		std::string id;
		int         rank = 0;
		int         mask = 0;
	};

	std::vector<Entry> list;
};
#endif
