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
#ifdef HAVE_CONFIG_H
#	include <config.h>
#endif
#include "questlog.h"

#include "Configuration.h"
#include "actors.h"
#include "audiomix.h"
#include "exult_constants.h"
#include "fnames.h"
#include "gameclk.h"
#include "gamewin.h"
#include "shapeid.h"
#include "ucmachine.h"
#include "utils.h"

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <iostream>
#include <string>

namespace {
	// The hint file, next to quests.txt in the patch folder.
	constexpr const char* QUEST_HINTS_FILE = "<PATCH>/quest_hints.txt";

	// Quest conditions asking the running game.
	class Game_quest_world : public Quest_world {
	public:
		int flag(int n) override {
			Usecode_machine* uc = Game_window::get_instance()->get_usecode();
			return uc && uc->get_global_flag_bool(n) ? 1 : 0;
		}

		int npcflag(int npc, int f) override {
			Actor* a = Game_window::get_instance()->get_npc(npc);
			return a && a->get_flag(f) ? 1 : 0;
		}

		int have(int shape, int frame, int qual) override {
			// Same as UI_count_objects with the party (-357).
			Actor*    party[16];
			const int cnt   = Game_window::get_instance()->get_party(party, 1);
			int       total = 0;
			for (int i = 0; i < cnt; i++) {
				total += party[i]->count_objects(shape, qual, frame);
			}
			return total;
		}

		int static_int(int n) override {
			Usecode_machine* uc = Game_window::get_instance()->get_usecode();
			return uc ? uc->get_static_int(n) : 0;
		}
	};

	Game_quest_world game_world;

	long clock_minutes() {
		const Game_clock* clk = Game_window::get_instance()->get_clock();
		return (static_cast<long>(clk->get_day()) * 24 + clk->get_hour()) * 60 + clk->get_minute();
	}

	void report(const std::vector<std::string>& errors) {
		for (const std::string& e : errors) {
			std::cerr << "Quest journal: " << e << std::endl;
		}
	}
}    // namespace

Quest_log& Quest_log::get_instance() {
	static Quest_log instance;
	return instance;
}

Quest_world& Quest_log::world() {
	return game_world;
}

void Quest_log::clear() {
	defs.clear();
	state.clear();
	hints.clear();
	reveals.clear();
	hints_tried = false;
	loaded      = false;
	legacy_save = false;
	last_poll   = -1;
}

void Quest_log::load() {
	clear();
	if (!is_system_path_defined("<PATCH>") || !U7exists(PATCH_QUESTS)) {
		return;
	}
	try {
		auto in = U7open_in(PATCH_QUESTS, true);
		if (!in) {
			return;
		}
		std::vector<std::string> errors;
		defs.parse(*in, "quests.txt", errors);
		report(errors);
	} catch (const std::exception& e) {
		std::cerr << "Quest journal: cannot read quests.txt: " << e.what() << std::endl;
		defs.clear();
	}
	if (defs.quests().empty()) {
		return;
	}
	loaded = true;
	if (U7exists(QUESTLOGTXT)) {
		try {
			auto in = U7open_in(QUESTLOGTXT, true);
			if (in) {
				std::vector<std::string> errors;
				state.read(*in, &errors);
				report(errors);
			}
		} catch (const std::exception& e) {
			std::cerr << "Quest journal: cannot read questlog.txt: " << e.what() << std::endl;
			state.clear();
		}
	} else {
		// No log. A new game is at day 0; a later day means a save made before
		// the journal, so changes found now have no known day.
		legacy_save = Game_window::get_instance()->get_clock()->get_day() > 0;
	}
	if (U7exists(QUESTHINTSTXT)) {
		try {
			auto in = U7open_in(QUESTHINTSTXT, true);
			if (in) {
				std::vector<std::string> errors;
				reveals.read(*in, &errors);
				for (const std::string& e : errors) {
					std::cerr << "Quest hints: " << e << std::endl;
				}
			}
		} catch (const std::exception& e) {
			std::cerr << "Quest hints: cannot read qhints.txt: " << e.what() << std::endl;
			reveals.clear();
		}
	}
	quiet = true;
	evaluate();
	quiet = false;
	if (std::getenv("EXULT_QUEST_TRACE") != nullptr) {
		// Which givers get a portrait in the journal (Mui_quest_journal.cc uses the same test).
		Game_window* gwin = Game_window::get_instance();
		for (const Quest_def& d : defs.quests()) {
			std::string why  = "no giver line";
			int         face = -1;
			std::string name;
			if (d.giver >= 0) {
				const Actor* npc = gwin->get_npc(d.giver);
				if (!npc) {
					why = "no such NPC";
				} else {
					name = npc->get_npc_name();
					face = npc->get_face_shapenum();
					ShapeID      sid(face, 0, SF_FACES_VGA);
					Shape_frame* fr = face >= 0 ? sid.get_shape() : nullptr;
					why             = face < 0 ? "no face number"
											   : (fr && fr->get_width() > 0 && fr->get_height() > 0 ? "portrait" : "face shape empty");
				}
			}
			std::cerr << "QUEST-FACE " << d.id << " giver=" << d.giver << " name='" << name << "' face=" << face << " -> " << why
					  << std::endl;
		}
	}
}

int Quest_log::evaluate() {
	if (!available()) {
		return 0;
	}
	const int day = legacy_save ? -1 : Game_window::get_instance()->get_clock()->get_day();
	last_poll     = clock_minutes();
	// EXULT_QUEST_TRACE=1 reports what the polls cost (perf-check.sh reads it).
	static const bool trace = std::getenv("EXULT_QUEST_TRACE") != nullptr;
	const auto        t0    = trace ? std::chrono::steady_clock::now() : std::chrono::steady_clock::time_point();
	const unsigned    seq0  = state.last_seq();
	const int         n     = state.evaluate(defs, game_world, day);
	legacy_save             = false;
	if (trace) {
		static long   count = 0;
		static double total = 0;
		const double  us    = std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - t0).count();
		count++;
		total += us;
		std::cerr << "QUEST-TIMING polls=" << count << " last_us=" << us << " avg_us=" << total / count << std::endl;
	}
	if (n > 0 && !quiet) {
		// Journal steps just made: a sting plays for the ones a rule names (music_states.txt; nothing without the option).
		for (const Quest_entry& e : state.entries()) {
			if (e.seq > seq0) {
				Audio_mix::get().sting_quest(e.id, quest_status_name(e.state));
			}
		}
	}
	return n;
}

void Quest_log::tick() {
	if (!available()) {
		return;
	}
	const long now = clock_minutes();
	// Also re-poll if the clock went backwards (set by a cheat or a load).
	if (last_poll < 0 || now < last_poll || now - last_poll >= 5) {
		evaluate();
	}
}

void Quest_log::write() {
	if (!available()) {
		return;
	}
	evaluate();
	auto out = U7open_out(QUESTLOGTXT, true);
	if (!out) {
		return;
	}
	// A header keeps the file non-empty even when nothing is known yet.
	*out << "# quest journal log: id|state|day|seq\n";
	state.write(*out);
	out.reset();    // Close the log before the next file.
	// Revealed hints: a file only when there is one, so a save without reveals is unchanged.
	if (!reveals.empty()) {
		if (auto hout = U7open_out(QUESTHINTSTXT, true)) {
			reveals.write(*hout);
		}
	}
}

bool Quest_log::hints_enabled() {
	std::string yn;
	config->value("config/gameplay/quest_journal_hints", yn, "no");
	return yn == "yes";
}

int Quest_log::hints_for(const Quest_def& def, std::string (&texts)[Quest_hints::tier_total]) {
	for (auto& t : texts) {
		t.clear();
	}
	if (!available() || !hints_enabled()) {
		return -1;
	}
	if (!hints_tried) {
		hints_tried = true;
		if (is_system_path_defined("<PATCH>") && U7exists(QUEST_HINTS_FILE)) {
			try {
				auto in = U7open_in(QUEST_HINTS_FILE, true);
				if (in) {
					std::vector<std::string> errors;
					hints.parse(*in, "quest_hints.txt", errors);
					for (const std::string& e : errors) {
						std::cerr << "Quest hints: " << e << std::endl;
					}
				}
			} catch (const std::exception& e) {
				std::cerr << "Quest hints: cannot read quest_hints.txt: " << e.what() << std::endl;
				hints.clear();
			}
		}
	}
	if (hints.empty()) {
		return -1;
	}
	const Quest_entry* e    = state.find(def.id);
	const Quest_status st   = e ? e->state : Quest_status::unknown;
	const int          step = st == Quest_status::started ? def.current_step(game_world) : -1;
	const int          rank = Quest_hints::stage_rank(st, step);
	if (rank < 0) {
		return -1;
	}
	bool any = false;
	for (int t = 0; t < Quest_hints::tier_total; t++) {
		if (const std::string* s = hints.pick(def.id, st, step, t)) {
			texts[t] = *s;
			any      = true;
		}
	}
	return any ? rank : -1;
}

bool Quest_log::hint_revealed(const Quest_def& def, int rank, int tier) const {
	return reveals.revealed(def.id, rank, tier);
}

bool Quest_log::reveal_hint(const Quest_def& def, int rank, int tier) {
	return reveals.reveal(def.id, rank, tier);
}

bool Quest_log::show_all() {
	std::string yn;
	config->value("config/gameplay/quest_journal_show_all", yn, "no");
	return yn == "yes";
}
