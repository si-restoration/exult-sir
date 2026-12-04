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
#include "quest_hints.h"

#include <iostream>
#include <sstream>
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
using S = Quest_status;

static Quest_hints load(const std::string& text, std::vector<std::string>& errors) {
	Quest_hints h;
	h.parse_text(text, "quest_hints.txt", errors);
	return h;
}

// The text of a tier (0 Hint 1, 1 Hint 2, 2 Solution), or "<none>".
static std::string at(const Quest_hints& h, const char* id, S st, int step, int tier) {
	const std::string* p = h.pick(id, st, step, tier);
	return p ? *p : std::string("<none>");
}

static const char* good = "# a comment\n"
						  "hints tale\n"
						  "  hint: known/nudge     => Ask around.\n"
						  "  hint: started/nudge   => Hear him out.\n"
						  "  hint: started/direction => He tells it in\n"
						  "  + parts, over many visits.\n"
						  "  hint: started/answer  => Visit him daily.\n"
						  "  hint: step:2/nudge    => The second part.\n"
						  "  hint: step:2/answer   => Go to the inn.   # trailing comment\n"
						  "hints ledger\n"
						  "  hint: started/nudge => The storeroom.\n";

static void test_basic() {
	std::vector<std::string> e;
	Quest_hints              h = load(good, e);
	CHECK(e.empty());
	CHECK(!h.empty() && h.has("tale") && h.has("ledger") && !h.has("nope"));
	CHECK(at(h, "tale", S::known, -1, 0) == "Ask around.");
	CHECK(at(h, "tale", S::started, -1, 0) == "Hear him out.");
	// A continuation line joins with a space; a comment is dropped.
	CHECK(at(h, "tale", S::started, -1, 1) == "He tells it in parts, over many visits.");
	CHECK(at(h, "tale", S::started, 1, 2) == "Go to the inn.");
}

// Hints belong to a stage; all three tiers of the stage are given, no time gating.
static void test_stages_and_tiers() {
	std::vector<std::string> e;
	Quest_hints              h = load(good, e);
	// Not known, completed, failed: nothing.
	for (int t = 0; t < 3; t++) {
		CHECK(at(h, "tale", S::unknown, -1, t) == "<none>");
		CHECK(at(h, "tale", S::completed, 1, t) == "<none>");
		CHECK(at(h, "tale", S::failed, 1, t) == "<none>");
	}
	// All three tiers of a stage at once.
	CHECK(at(h, "tale", S::started, -1, 0) == "Hear him out.");
	CHECK(at(h, "tale", S::started, -1, 1) == "He tells it in parts, over many visits.");
	CHECK(at(h, "tale", S::started, -1, 2) == "Visit him daily.");
	// step:2 is the second step line (cur_step 1). It has no direction tier of its own, so Hint 2 falls back
	// to the nearest earlier stage that has one.
	CHECK(at(h, "tale", S::started, 1, 0) == "The second part.");
	CHECK(at(h, "tale", S::started, 1, 1) == "He tells it in parts, over many visits.");
	CHECK(at(h, "tale", S::started, 1, 2) == "Go to the inn.");
	// step:1 (cur_step 0) has no hints of its own: the started stage answers.
	CHECK(at(h, "tale", S::started, 0, 0) == "Hear him out.");
	// A known stage with only a nudge has no other tier.
	CHECK(at(h, "tale", S::known, -1, 1) == "<none>" && at(h, "tale", S::known, -1, 2) == "<none>");
	// A quest with no stage that has anything for it, or no block, shows none.
	CHECK(at(h, "ledger", S::known, -1, 0) == "<none>");
	CHECK(at(h, "ledger", S::started, 3, 0) == "The storeroom.");
	CHECK(at(h, "unknown_quest", S::started, -1, 0) == "<none>");
	CHECK(h.pick("unknown_quest", S::known, -1, 0) == nullptr);
	CHECK(h.pick("tale", S::started, -1, 3) == nullptr && h.pick("tale", S::started, -1, -1) == nullptr);
	// The stage rank the reveals are kept under.
	CHECK(Quest_hints::stage_rank(S::known, -1) == 0 && Quest_hints::stage_rank(S::started, -1) == 1);
	CHECK(Quest_hints::stage_rank(S::started, 0) == 2 && Quest_hints::stage_rank(S::started, 1) == 3);
	CHECK(Quest_hints::stage_rank(S::unknown, -1) == -1 && Quest_hints::stage_rank(S::completed, 2) == -1);
}

// The old 'reveal: D A' line still loads and no longer changes what is picked.
static void test_reveal_line() {
	std::vector<std::string> e;
	Quest_hints              h = load(
            "reveal: 2 5\nhints a\n hint: started/nudge => N\n hint: started/direction => D\n hint: started/answer => A\n", e);
	CHECK(e.empty());
	CHECK(at(h, "a", S::started, -1, 0) == "N" && at(h, "a", S::started, -1, 1) == "D" && at(h, "a", S::started, -1, 2) == "A");
	// A bad or repeated line is still reported, as before.
	e.clear();
	Quest_hints bad = load("reveal: 5 2\n", e);
	CHECK(e.size() == 1);
	e.clear();
	Quest_hints twice = load("reveal: 1 2\nreveal: 3 4\n", e);
	CHECK(e.size() == 1);
}

// What the player revealed: per quest, stage rank and tier; the save text round-trips.
static void test_reveals() {
	Quest_hint_reveals r;
	CHECK(r.empty() && !r.revealed("tale", 1, 0));
	CHECK(r.reveal("tale", 1, 0) && !r.reveal("tale", 1, 0));
	CHECK(r.revealed("tale", 1, 0) && !r.revealed("tale", 1, 1) && !r.revealed("tale", 2, 0) && !r.revealed("ledger", 1, 0));
	CHECK(r.reveal("tale", 1, 2) && r.reveal("tale", 3, 1) && r.reveal("ledger", 0, 0));
	CHECK(!r.reveal("tale", 1, 3) && !r.reveal("tale", -1, 0));
	std::ostringstream out;
	r.write(out);
	Quest_hint_reveals       back;
	std::vector<std::string> e;
	CHECK(back.read_text(out.str(), &e) == 3 && e.empty());
	CHECK(back.revealed("tale", 1, 0) && back.revealed("tale", 1, 2) && !back.revealed("tale", 1, 1));
	CHECK(back.revealed("tale", 3, 1) && back.revealed("ledger", 0, 0));
	// Bad lines are skipped and reported; good ones stay.
	Quest_hint_reveals bad;
	e.clear();
	CHECK(bad.read_text("# c\ntale|1|1\nBad Id|1|1\ntale|1|2\nx|y|1\nq|1|9\nq|1\n\nok|0|7\n", &e) == 2);
	CHECK(e.size() == 5 && bad.revealed("tale", 1, 0) && bad.revealed("ok", 0, 2));
	Quest_hint_reveals none;
	CHECK(none.read_text("", &e) == 0 && none.empty());
}

static void test_errors() {
	std::vector<std::string> e;
	// Each bad hint is skipped on its own; the good ones stay.
	Quest_hints h
			= load("hint: known/nudge => no block\n"                      // 1
				   "hints Bad Id\n"                                       // 2
				   "  hint: known/nudge => lost\n"                        // 3 (skipped silently)
				   "hints a\n"                                            // 4
				   "  hint: nowhere/nudge => bad stage\n"                 // 5
				   "  + its continuation is not reported again\n"         // 6
				   "  hint: known/shout => bad tier\n"                    // 7
				   "  hint: known nudge => no slash\n"                    // 8
				   "  hint: step:0/nudge => step numbers start at 1\n"    // 9
				   "  hint: known/nudge =>\n"                             // 10
				   "  hint: known/nudge => good one\n"                    // 11
				   "  hint: known/nudge => repeated\n"                    // 12
				   "  colour: red\n"                                      // 13
				   "  garbage\n"                                          // 14
				   "hints b\n"
				   "  hint: started/answer => fine\n",
				   e);
	CHECK(e.size() == 10);
	CHECK(!e.empty() && e[0] == "quest_hints.txt:1: hint outside a hints block");
	CHECK(e.size() > 1 && e[1] == "quest_hints.txt:2: bad quest id 'Bad Id' (use a-z, 0-9, _)");
	CHECK(e.size() > 2 && e[2].find("quest_hints.txt:5: ") == 0);
	CHECK(e.size() > 3 && e[3].find("quest_hints.txt:7: ") == 0);
	CHECK(e.size() > 4 && e[4].find("quest_hints.txt:8: ") == 0);
	CHECK(e.size() > 5 && e[5].find("quest_hints.txt:9: ") == 0);
	CHECK(e.size() > 6 && e[6] == "quest_hints.txt:10: hint: empty text");
	CHECK(e.size() > 7 && e[7] == "quest_hints.txt:12: hint: repeated stage and tier");
	CHECK(at(h, "a", S::known, -1, 0) == "good one");
	CHECK(at(h, "b", S::started, -1, 2) == "fine");
	CHECK(!h.has("Bad Id"));
	// Nothing at all, and a file that is only comments.
	e.clear();
	Quest_hints none = load("", e);
	CHECK(none.empty() && e.empty());
	Quest_hints cm = load("# nothing here\n\n   \n", e);
	CHECK(cm.empty() && e.empty());
	// No trailing newline, CRLF line ends and a BOM.
	Quest_hints crlf = load("\xEF\xBB\xBFhints a\r\n hint: known/nudge => x\r\n hint: known/answer => y", e);
	CHECK(e.empty() && at(crlf, "a", S::known, -1, 2) == "y" && at(crlf, "a", S::known, -1, 0) == "x");
	// Tiers out of order and a repeated block: the later block replaces the earlier.
	Quest_hints ooo
			= load("hints a\n hint: started/answer => A\n hint: started/nudge => N\n"
				   "hints a\n hint: started/nudge => N2\n",
				   e);
	CHECK(e.empty() && at(ooo, "a", S::started, -1, 0) == "N2" && at(ooo, "a", S::started, -1, 2) == "<none>");
}

// A big file parses without trouble (the ASan/UBSan run reads this too).
static void test_large() {
	std::string text;
	for (int i = 0; i < 20000; i++) {
		text += "hints q" + std::to_string(i) + "\n  hint: started/nudge => " + std::string(30, 'x') + "\n";
	}
	std::vector<std::string> e;
	Quest_hints              h = load(text, e);
	CHECK(e.empty() && h.has("q19999") && at(h, "q123", S::started, -1, 0).size() == 30);
	// A single very long line.
	e.clear();
	Quest_hints l = load("hints a\n hint: known/nudge => " + std::string(200000, 'y') + "\n", e);
	CHECK(e.empty() && at(l, "a", S::known, -1, 0).size() == 200000);
}

int main() {
	test_basic();
	test_stages_and_tiers();
	test_reveal_line();
	test_reveals();
	test_errors();
	test_large();
	std::cout << passed << " passed, " << failed << " failed" << std::endl;
	return failed == 0 ? 0 : 1;
}
