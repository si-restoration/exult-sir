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
#include "codexlog.h"

#include "Configuration.h"
#include "actors.h"
#include "fnames.h"
#include "gameclk.h"
#include "gamewin.h"
#include "questlog.h"
#include "utils.h"
#include "worldmap.h"

#include <iostream>
bool Codex_log::is_active = false;

namespace {
	std::string yes_no(const char* key, const char* fallback) {
		std::string yn;
		config->value(key, yn, fallback);
		return yn;
	}

	// Codex conditions asking the game: the quest journal's questions plus the counters.
	class Codex_world : public Quest_world {
	public:
		int flag(int n) override {
			return Quest_log::get_instance().world().flag(n);
		}

		int npcflag(int npc, int f) override {
			return Quest_log::get_instance().world().npcflag(npc, f);
		}

		int have(int shape, int frame, int qual) override {
			return Quest_log::get_instance().world().have(shape, frame, qual);
		}

		int static_int(int n) override {
			return Quest_log::get_instance().world().static_int(n);
		}

		int killed(int shape) override {
			return Codex_log::get_instance().counters().killed(shape);
		}

		int met(int shape) override {
			return Codex_log::get_instance().counters().met(shape) ? 1 : 0;
		}

		int opened(int shape, int frame, int qual) override {
			return Codex_log::get_instance().counters().opened(shape, frame, qual);
		}
	};

	Codex_world codex_world;

	bool party_side(const Actor* a) {
		return a && (a->is_in_party() || a == Game_window::get_instance()->get_main_actor());
	}

	void report(const std::vector<std::string>& errors) {
		for (const std::string& e : errors) {
			std::cerr << "Codex: " << e << std::endl;
		}
	}
}    // namespace

Codex_log& Codex_log::get_instance() {
	static Codex_log instance;
	return instance;
}

Quest_world& Codex_log::world() {
	return codex_world;
}

bool Codex_log::option_enabled() {
	return yes_no("config/gameplay/codex/enabled", "no") == "yes";
}

bool Codex_log::show_stats() {
	return yes_no("config/gameplay/codex/show_stats", "no") == "yes";
}

bool Codex_log::show_total() {
	return yes_no("config/gameplay/codex/show_total", "no") == "yes";
}

bool Codex_log::journey_page() {
	return yes_no("config/gameplay/codex/journey", "yes") == "yes";
}

void Codex_log::clear() {
	defs.clear();
	count.clear();
	dirty     = false;
	is_active = false;
}

int Codex_log::load_text(const std::string& text, std::vector<std::string>& errors) {
	defs.clear();
	const int n = defs.parse_text(text, "codex.txt", errors);
	is_active   = !defs.entries().empty();
	return n;
}

void Codex_log::load() {
	clear();
	if (!option_enabled() || !is_system_path_defined("<PATCH>") || !U7exists(PATCH_CODEX)) {
		return;
	}
	try {
		auto in = U7open_in(PATCH_CODEX, true);
		if (!in) {
			return;
		}
		std::vector<std::string> errors;
		defs.parse(*in, "codex.txt", errors);
		report(errors);
	} catch (const std::exception& e) {
		std::cerr << "Codex: cannot read codex.txt: " << e.what() << std::endl;
		defs.clear();
	}
	if (defs.entries().empty()) {
		return;
	}
	is_active = true;
	if (U7exists(GAMEDAT_CODEX)) {
		try {
			auto in = U7open_in(GAMEDAT_CODEX, true);
			if (in) {
				std::vector<std::string> errors;
				count.read(*in, &errors);
				report(errors);
			}
		} catch (const std::exception& e) {
			std::cerr << "Codex: cannot read the saved counters: " << e.what() << std::endl;
			count.clear();
		}
	}
}

void Codex_log::write() {
	if (!is_active) {
		return;
	}
	if (count.empty()) {
		// Nothing counted: a save made now has no codex file.
		U7remove(GAMEDAT_CODEX);
		return;
	}
	auto out = U7open_out(GAMEDAT_CODEX, true);
	if (!out) {
		return;
	}
	count.write(*out);
	dirty = false;
}

void Codex_log::on_target(const Actor* self, const Game_object* target) {
	if (!is_active || !self || !target) {
		return;
	}
	const Actor* other = target->as_actor();
	if (!other || other == self) {
		return;
	}
	// A creature the party fights is met, whichever side picked the other.
	const bool self_party  = party_side(self);
	const bool other_party = party_side(other);
	if (self_party == other_party) {
		return;
	}
	Codex_log& log = get_instance();
	if (log.count.note_met((self_party ? other : self)->get_shapenum())) {
		log.dirty = true;
	}
}

void Codex_log::on_death(const Actor* victim, const Game_object* attacker) {
	if (!is_active || !victim || party_side(victim)) {
		return;
	}
	const Actor* by = attacker ? attacker->as_actor() : nullptr;
	if (!party_side(by)) {
		return;
	}
	Codex_log& log = get_instance();
	log.count.note_killed(victim->get_shapenum());
	log.dirty = true;
}

void Codex_log::on_book(int shape, int frame, int quality) {
	if (!is_active) {
		return;
	}
	Codex_log& log = get_instance();
	log.count.note_opened(shape, frame, quality);
	log.dirty = true;
}

void Codex_log::on_items_removed(int shape, int amount) {
	if (!is_active) {
		return;
	}
	Codex_log& log = get_instance();
	if (shape >= 0 && shape == log.defs.gold_shape() && amount > 0) {
		log.count.note_gold_spent(amount);
		log.dirty = true;
	}
}

Codex_log::Journey Codex_log::journey() const {
	Journey j;
	j.days  = Game_window::get_instance()->get_clock()->get_day();
	j.kills = count.total_killed();
	j.gold  = count.gold_spent();
	if (World_map::enabled()) {
		j.places = int(World_map::get().store().visited_places().size());
	}
	return j;
}
