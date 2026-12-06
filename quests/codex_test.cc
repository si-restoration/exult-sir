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
#include "codex_defs.h"
#include "codex_state.h"
#include "item_tip.h"

#include <iostream>
#include <map>
#include <string>
#include <vector>
static int passed = 0;
static int failed = 0;
#define CHECK(cond)                                                                    \
	do {                                                                               \
		if (cond) {                                                                    \
			passed++;                                                                  \
		} else {                                                                       \
			failed++;                                                                  \
			std::cerr << "FAIL line " << __LINE__ << ": " #cond << '\n' << std::flush; \
		}                                                                              \
	} while (0)

// A world answering from the counters and a few flags.
class Fake_world : public Quest_world {
public:
	Codex_counters&    counters;
	std::map<int, int> flags;

	explicit Fake_world(Codex_counters& c) : counters(c) {}

	int flag(int n) override {
		return flags.count(n) ? flags[n] : 0;
	}

	int npcflag(int, int) override {
		return 0;
	}

	int have(int, int, int) override {
		return 0;
	}

	int static_int(int) override {
		return 0;
	}

	int killed(int shape) override {
		return counters.killed(shape);
	}

	int met(int shape) override {
		return counters.met(shape) ? 1 : 0;
	}

	int opened(int shape, int frame, int qual) override {
		return counters.opened(shape, frame, qual);
	}
};

static const char* sample = "# a stub\n"
							"gold: 644\n"
							"entry wolf\n"
							"  kind: monster\n"
							"  shape: 0x1B8\n"
							"  stats: killed 5\n"
							"  tier: met => A grey hunter.\n"
							"  tier: killed 3 => It goes for the throat\n"
							"  + and keeps circling.\n"
							"entry tome\n"
							"  kind: book\n"
							"  shape: 705\n"
							"  frame: 2\n"
							"  title: The Tome\n"
							"  tier: opened => A book in the Serpentine script.\n"
							"entry ophidians\n"
							"  kind: lore\n"
							"  title: The Ophidians\n"
							"  tier: flag(1200) => They keep to the old ways.\n";

static Codex_defs load(const char* text, std::vector<std::string>& errors) {
	Codex_defs d;
	d.parse_text(text, "codex.txt", errors);
	return d;
}

static void test_parse() {
	std::vector<std::string> errors;
	Codex_defs               d = load(sample, errors);
	CHECK(errors.empty());
	CHECK(d.entries().size() == 3);
	CHECK(d.gold_shape() == 644);
	const Codex_entry* w = d.find("wolf");
	CHECK(w && w->kind == Codex_kind::monster && w->shape == 0x1B8 && w->tiers.size() == 2 && w->stats);
	CHECK(w && w->tiers[1].text == "It goes for the throat and keeps circling.");
	CHECK(d.find_monster(0x1B8) == w);
	CHECK(d.find_monster(5) == nullptr);
	const Codex_entry* t = d.find_book(705, 2, 9);
	CHECK(t && t->id == "tome");
	CHECK(d.find_book(705, 3, 9) == nullptr);    // Another frame is another book.
	CHECK(d.find_book(706, 2, 9) == nullptr);
}

static void test_parse_errors() {
	std::vector<std::string> errors;
	Codex_defs               d
			= load("entry a\n kind: monster\n tier: met => x\nentry b\n kind: book\n shape: 1\n tier: opened => x\n"
				   "entry c\n kind: lore\n title: C\n tier: met => x\nentry d\n kind: monster\n shape: 2\n tier: bogus(1) => x\n"
				   "entry e\n kind: monster\n shape: 3\nentry f\n kind: monster\n shape: 4\n tier: met => ok\n",
				   errors);
	// a: no shape. b: a book needs a title. c: "met" needs a shape. d: unknown function. e: no tier. f is fine.
	CHECK(errors.size() == 5);
	CHECK(d.entries().size() == 1 && d.find("f"));
	errors.clear();
	Codex_defs q = load("entry x\n kind: monster\n shape: 1\n tier: flag(1) && killed(1) => ok\n", errors);
	CHECK(errors.empty() && q.entries().size() == 1);
	// killed() belongs to the codex file only: quests.txt must not accept it.
	std::string err;
	CHECK(!Quest_expr::parse("killed(5)", err));
	CHECK(Quest_expr::parse("killed(5)", err, true) != nullptr);
	errors.clear();
	Codex_defs z = load("", errors);
	CHECK(errors.empty() && z.entries().empty() && z.gold_shape() == -1);
}

static void test_tiers() {
	std::vector<std::string>        errors;
	Codex_defs                      d = load(sample, errors);
	Codex_counters                  c;
	Fake_world                      w(c);
	const Codex_entry*              wolf = d.find("wolf");
	std::vector<const std::string*> texts;
	bool                            stat = true;
	// Nothing met: absent, not an empty slot.
	CHECK(!wolf->resolve(w, &texts, &stat) && texts.empty() && !stat);
	c.note_met(0x1B8);
	texts.clear();
	CHECK(wolf->resolve(w, &texts, &stat) && texts.size() == 1 && !stat);
	c.note_killed(0x1B8);
	c.note_killed(0x1B8);
	texts.clear();
	CHECK(wolf->resolve(w, &texts, &stat) && texts.size() == 1);    // 2 kills: still only the first tier.
	c.note_killed(0x1B8);
	texts.clear();
	CHECK(wolf->resolve(w, &texts, &stat) && texts.size() == 2 && !stat);
	c.note_killed(0x1B8);
	c.note_killed(0x1B8);
	CHECK(wolf->resolve(w, &texts, &stat) && stat);    // 5 kills: the stat line shows.
	// A kill alone counts as meeting the creature.
	Codex_counters c2;
	Fake_world     w2(c2);
	c2.note_killed(0x1B8);
	texts.clear();
	CHECK(wolf->resolve(w2, &texts, &stat) && texts.size() == 1);
	// A book appears when opened, and reading it again changes nothing.
	const Codex_entry* tome = d.find("tome");
	CHECK(!tome->resolve(w, nullptr, nullptr));
	c.note_opened(705, 2, 0);
	CHECK(tome->resolve(w, nullptr, nullptr));
	texts.clear();
	tome->resolve(w, &texts, nullptr);
	c.note_opened(705, 2, 0);
	std::vector<const std::string*> again;
	tome->resolve(w, &again, nullptr);
	CHECK(texts.size() == again.size());
	// Lore from conversation: a global flag.
	const Codex_entry* lore = d.find("ophidians");
	CHECK(!lore->resolve(w, nullptr, nullptr));
	w.flags[1200] = 1;
	CHECK(lore->resolve(w, nullptr, nullptr));
}

static void test_counters() {
	Codex_counters c;
	CHECK(c.empty());
	CHECK(c.note_met(10) && !c.note_met(10));
	c.note_killed(10);
	c.note_killed(11);
	c.note_killed(11);
	c.note_opened(705, 0, 5);
	c.note_opened(705, 1, 5);
	c.note_gold_spent(120);
	c.note_gold_spent(-4);    // Ignored.
	c.note_killed(-1);        // Ignored.
	CHECK(c.killed(11) == 2 && c.total_killed() == 3 && c.met(11) && !c.met(12));
	CHECK(c.opened(705, 0, 5) == 1 && c.opened(705, -359, -359) == 2 && c.opened(705, 1, 6) == 0);
	CHECK(c.gold_spent() == 120);
	// Round trip, and equal counters give equal files.
	const std::string        text = c.to_text();
	Codex_counters           r;
	std::vector<std::string> errors;
	CHECK(r.read_text(text, &errors) > 0 && errors.empty());
	CHECK(r.to_text() == text);
	CHECK(r.killed(11) == 2 && r.total_killed() == 3 && r.opened(705, 1, 5) == 1 && r.gold_spent() == 120);
	// Bad lines are skipped and reported; good ones survive.
	Codex_counters b;
	errors.clear();
	b.read_text("codex 1\nkill 5 2\nkill x\nopen 1 2\nmystery 4\n\n# comment\nmet 9\n", &errors);
	CHECK(errors.size() == 3 && b.killed(5) == 2 && b.met(9));
	// Clear.
	b.clear();
	CHECK(b.empty() && b.total_killed() == 0);
}

static void test_item_tip() {
	Item_tip_facts f;
	CHECK(item_tip_lines(f, Item_tip_words()).empty());    // No name, no tip.
	f.name     = "Sword";
	auto lines = item_tip_lines(f, Item_tip_words());
	CHECK(lines.size() == 1 && lines[0] == "Sword");
	f.weight_tenths = 35;
	f.damage        = 8;
	f.armour        = 2;
	f.lore          = "Forged in Monitor.";
	lines           = item_tip_lines(f, Item_tip_words());
	CHECK(lines.size() == 5);
	CHECK(lines[1] == "Weight 3.5" && lines[2] == "Damage 8" && lines[3] == "Armour 2" && lines[4] == "Forged in Monitor.");
	Item_tip_words w;
	w.weight = "Gewicht: %1 Stein";
	f.damage = f.armour = -1;
	f.lore.clear();
	lines = item_tip_lines(f, w);
	CHECK(lines.size() == 2 && lines[1] == "Gewicht: 3.5 Stein");
	CHECK(item_tip_weight_text(0) == "0.0" && item_tip_weight_text(7) == "0.7" && item_tip_weight_text(120) == "12.0");
}

int main() {
	test_parse();
	test_parse_errors();
	test_tiers();
	test_counters();
	test_item_tip();
	std::cout << passed << " passed, " << failed << " failed" << std::endl;
	return failed == 0 ? 0 : 1;
}
