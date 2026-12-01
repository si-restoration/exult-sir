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
#ifndef QUESTLOG_H
#define QUESTLOG_H
#include "quest_hints.h"
#include "quest_state.h"

/*
 *  The Quest Journal's data. Reads <PATCH>/quests.txt, keeps the monotone
 *  state of each quest and saves it in <GAMEDAT>/questlog.txt. With no
 *  quests.txt nothing is read, polled or written.
 */
class Quest_log {
public:
	static Quest_log& get_instance();

	// True only when <PATCH>/quests.txt was loaded with at least one quest.
	bool available() const {
		return loaded && !defs.quests().empty();
	}

	// Drop everything (new game, restore, world cleared).
	void clear();
	// Read quests.txt and questlog.txt, then evaluate once. Call when the
	// world and the usecode flags have been read.
	void load();
	// Evaluate every quest now. Returns the number that changed.
	int evaluate();
	// Called as the game clock moves; evaluates at most every 5 game minutes.
	void tick();
	// Evaluate, then write <GAMEDAT>/questlog.txt. Called before a save.
	void write();
	// config/gameplay/quest_journal_show_all (missing = no).
	static bool show_all();

	// config/gameplay/quest_journal_hints (missing = no).
	static bool hints_enabled();
	// The hint for a quest as it stands now, or null: the option is off, there
	// is no <PATCH>/quest_hints.txt, the quest has none, or it is not known or
	// started. <PATCH>/quest_hints.txt is read on the first call with the
	// option on, never before and never with it off.
	const std::string* hint_for(const Quest_def& def);
	const Quest_defs& get_defs() const {
		return defs;
	}

	const Quest_state& get_state() const {
		return state;
	}

	// The game as the conditions see it (for Quest_def::current_step).
	Quest_world& world();

private:
	Quest_log() = default;
	Quest_defs  defs;
	Quest_state state;
	Quest_hints hints;
	bool        hints_tried = false;    // quest_hints.txt was looked for.
	bool        loaded = false;
	// A save from before the journal: derive states but leave the day blank.
	bool legacy_save = false;
	long last_poll   = -1;    // Game minutes of the last evaluation.
};
#endif
