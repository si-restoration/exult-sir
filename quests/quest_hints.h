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
 *      reveal: 1 3                       (optional, once: game days before the
 *                                         direction and the answer tier show)
 *      hints hawk_tales
 *        hint: started/nudge     => Hawk likes company.
 *        hint: step:2/direction  => His next tale comes on a later visit.
 *        + a continuation line, as in quests.txt
 *
 *  A stage is 'known', 'started' (no step true yet) or 'step:N' (the Nth step
 *  line of the quest is the current one, as Quest_def::current_step counts).
 *  A tier is 'nudge', 'direction' or 'answer'. No new condition syntax: the
 *  stage follows the conditions already in quests.txt.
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
	int parse(std::istream& in, const std::string& name, std::vector<std::string>& errors);
	int parse_text(std::string_view text, const std::string& name, std::vector<std::string>& errors);
	void clear();
	bool empty() const {
		return blocks.empty();
	}
	// True if the file has a block for this quest.
	bool has(std::string_view id) const;
	// The hint to show, or null. 'cur_step' is Quest_def::current_step (-1 =
	// none). Only a known or started quest has hints. 'days' is the whole game
	// days the quest has been in its state; -1 (not known) shows the nudge only.
	// The highest revealed tier of the nearest stage that has one wins; a stage
	// with none falls back to the nearest earlier stage.
	const std::string* pick(std::string_view id, Quest_status status, int cur_step, int days) const;
	// Days before a tier is revealed (the nudge is always 0).
	int reveal_days(int tier) const {
		return tier <= nudge ? 0 : reveal[tier];
	}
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
	int                reveal[tier_total] = {0, 1, 3};
};
#endif
