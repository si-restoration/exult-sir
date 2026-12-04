/*
 *  Tests for the quest expression parser, the quests.txt parser and the
 *  monotone state machine. No game files, no window.
 *  Build and run:  make -C quests check
 */
#include "quest_defs.h"
#include "quest_expr.h"
#include "quest_state.h"

#include <iostream>
#include <map>
#include <string>
#include <utility>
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

// A world made of maps, counting every call.
class Fake_world : public Quest_world {
public:
	std::map<int, int>                 flags;
	std::map<std::pair<int, int>, int> npcflags;
	std::map<int, int>                 statics;
	int                                have_count = 0;    // Result of have().
	int                                last_shape = 0, last_frame = 0, last_qual = 0;
	int                                calls = 0;

	int flag(int n) override {
		calls++;
		return flags.count(n) ? flags[n] : 0;
	}

	int npcflag(int npc, int f) override {
		calls++;
		auto it = npcflags.find({npc, f});
		return it == npcflags.end() ? 0 : it->second;
	}

	int have(int shape, int frame, int qual) override {
		calls++;
		last_shape = shape;
		last_frame = frame;
		last_qual  = qual;
		return have_count;
	}

	int static_int(int n) override {
		calls++;
		return statics.count(n) ? statics[n] : 0;
	}
};

// Evaluate; -999 if it does not parse.
static int ev(const std::string& text, Fake_world& w) {
	std::string err;
	auto        e = Quest_expr::parse(text, err);
	return e ? e->eval(w) : -999;
}

static bool bad(const std::string& text) {
	std::string err;
	auto        e = Quest_expr::parse(text, err);
	return !e && !err.empty();
}

static void test_operators() {
	Fake_world w;
	w.flags[1] = 1;
	w.flags[2] = 0;
	CHECK(ev("7", w) == 7);
	CHECK(ev("0x1F", w) == 31);
	CHECK(ev("0X10", w) == 16);
	CHECK(ev("-5", w) == -5);
	CHECK(ev("(7)", w) == 7);
	CHECK(ev("flag(1)", w) == 1);
	CHECK(ev("flag(2)", w) == 0);
	CHECK(ev("FLAG(1)", w) == 1);
	CHECK(ev("flag(0x1)", w) == 1);
	CHECK(ev("1 == 1", w) == 1 && ev("1 == 2", w) == 0);
	CHECK(ev("1 != 2", w) == 1 && ev("2 != 2", w) == 0);
	CHECK(ev("1 < 2", w) == 1 && ev("2 < 2", w) == 0);
	CHECK(ev("2 <= 2", w) == 1 && ev("3 <= 2", w) == 0);
	CHECK(ev("3 > 2", w) == 1 && ev("2 > 2", w) == 0);
	CHECK(ev("2 >= 2", w) == 1 && ev("1 >= 2", w) == 0);
	CHECK(ev("not 0", w) == 1 && ev("not 5", w) == 0);
	CHECK(ev("!0", w) == 1 && ev("!flag(1)", w) == 0);
	CHECK(ev("not not 3", w) == 1);
	CHECK(ev("1 and 1", w) == 1 && ev("1 and 0", w) == 0 && ev("0 and 1", w) == 0);
	CHECK(ev("1 && 1", w) == 1 && ev("1 && 0", w) == 0);
	CHECK(ev("0 or 0", w) == 0 && ev("1 or 0", w) == 1 && ev("0 or 1", w) == 1);
	CHECK(ev("0 || 1", w) == 1 && ev("0 || 0", w) == 0);
	// and/or give 0 or 1, not the operand.
	CHECK(ev("5 and 9", w) == 1);
	CHECK(ev("0 or 9", w) == 1);
	// Words are case-insensitive.
	CHECK(ev("1 AND NOT 0", w) == 1);
	CHECK(ev("0 Or 1", w) == 1);
}

static void test_precedence() {
	Fake_world w;
	// and binds tighter than or.
	CHECK(ev("1 or 0 and 0", w) == 1);
	CHECK(ev("(1 or 0) and 0", w) == 0);
	CHECK(ev("0 and 0 or 1", w) == 1);
	CHECK(ev("0 and (0 or 1)", w) == 0);
	// not binds tighter than and, looser than comparison.
	CHECK(ev("not 1 and 0", w) == 0);
	CHECK(ev("not 0 and 1", w) == 1);
	CHECK(ev("not 1 == 2", w) == 1);    // not (1 == 2)
	CHECK(ev("not (1 == 1)", w) == 0);
	// Comparison binds tighter than and/or.
	CHECK(ev("1 < 2 and 3 > 2", w) == 1);
	CHECK(ev("1 == 2 or 2 == 2", w) == 1);
	// Comparison chains left to right.
	CHECK(ev("1 < 2 == 1", w) == 1);    // (1 < 2) == 1
	CHECK(ev("3 > 2 > 0", w) == 1);     // (3 > 2) > 0
	// ! followed by = is not-equal.
	CHECK(ev("1 !=2", w) == 1);
	CHECK(ev("!(1 != 2)", w) == 0);
	// Nesting.
	CHECK(ev("((((1))))", w) == 1);
}

static void test_calls() {
	Fake_world w;
	w.flags[0x22B]      = 1;
	w.npcflags[{40, 4}] = 1;
	w.statics[12]       = 33;
	w.have_count        = 3;
	CHECK(ev("flag(0x22B)", w) == 1);
	CHECK(ev("npcflag(40, 4)", w) == 1);
	CHECK(ev("npcflag(40, 5)", w) == 0);
	CHECK(ev("static(12)", w) == 33);
	CHECK(ev("static(13)", w) == 0);
	CHECK(ev("static(12) == 33", w) == 1);
	// have(): omitted frame and quality are -359.
	CHECK(ev("have(649)", w) == 3);
	CHECK(w.last_shape == 649 && w.last_frame == -359 && w.last_qual == -359);
	CHECK(ev("have(649, 4)", w) == 3);
	CHECK(w.last_shape == 649 && w.last_frame == 4 && w.last_qual == -359);
	CHECK(ev("have(642, 19, 52)", w) == 3);
	CHECK(w.last_shape == 642 && w.last_frame == 19 && w.last_qual == 52);
	CHECK(ev("have(649, -359, 5)", w) == 3 && w.last_frame == -359 && w.last_qual == 5);
	// Arguments are expressions.
	w.flags[7] = 1;
	CHECK(ev("flag(1 + 0)", w) == -999);            // no arithmetic
	CHECK(ev("flag(static(12) == 33)", w) == 0);    // flag(1)
	w.flags[1] = 1;
	CHECK(ev("flag(static(12) == 33)", w) == 1);
	CHECK(ev("have(649) >= 3 and have(649) < 4", w) == 1);
}

static void test_short_circuit() {
	Fake_world w;
	w.flags[1] = 0;
	w.flags[2] = 1;
	w.calls    = 0;
	CHECK(ev("flag(1) and have(9)", w) == 0);
	CHECK(w.calls == 1);    // have() never ran
	w.calls = 0;
	CHECK(ev("flag(2) or have(9)", w) == 1);
	CHECK(w.calls == 1);
	w.calls = 0;
	CHECK(ev("flag(2) and flag(1)", w) == 0);
	CHECK(w.calls == 2);
	w.calls = 0;
	CHECK(ev("flag(1) or flag(1)", w) == 0);
	CHECK(w.calls == 2);
	// Nested.
	w.calls = 0;
	CHECK(ev("flag(1) and (flag(2) or have(5)) and have(6)", w) == 0);
	CHECK(w.calls == 1);
	w.calls = 0;
	CHECK(ev("flag(2) or flag(1) and have(5)", w) == 1);
	CHECK(w.calls == 1);
}

static void test_malformed() {
	CHECK(bad(""));
	CHECK(bad("   "));
	CHECK(bad("and"));
	CHECK(bad("1 and"));
	CHECK(bad("or 1"));
	CHECK(bad("not"));
	CHECK(bad("(1"));
	CHECK(bad("1)"));
	CHECK(bad("1 2"));
	CHECK(bad("flag"));
	CHECK(bad("flag("));
	CHECK(bad("flag()"));
	CHECK(bad("flag(1"));
	CHECK(bad("flag(1,2)"));
	CHECK(bad("npcflag(1)"));
	CHECK(bad("npcflag(1,2,3)"));
	CHECK(bad("have()"));
	CHECK(bad("have(1,2,3,4)"));
	CHECK(bad("static(1,2)"));
	CHECK(bad("frob(1)"));
	CHECK(bad("1 = 1"));
	CHECK(bad("1 & 1"));
	CHECK(bad("1 | 1"));
	CHECK(bad("12abc"));
	CHECK(bad("0x"));
	CHECK(bad("0xZZ"));
	CHECK(bad("99999999999"));
	CHECK(bad("flag(1) $"));
	CHECK(bad("-"));
	CHECK(bad("- flag(1)"));
	CHECK(bad("1 < "));
	CHECK(bad("1 < < 2"));
	// Nesting depth is bounded.
	std::string deep(200, '(');
	deep += "1" + std::string(200, ')');
	CHECK(bad(deep));
	std::string nots;
	for (int i = 0; i < 200; i++) {
		nots += "not ";
	}
	CHECK(bad(nots + "1"));
	// A reasonable depth works.
	Fake_world  w;
	std::string ok(20, '(');
	ok += "1" + std::string(20, ')');
	CHECK(ev(ok, w) == 1);
}

// Parse a file and return the defs; errors are collected.
static Quest_defs load(const std::string& text, std::vector<std::string>& errors, int* added = nullptr) {
	Quest_defs defs;
	int        n = defs.parse_text(text, "t.txt", errors);
	if (added) {
		*added = n;
	}
	return defs;
}

static void test_defs_basic() {
	const char*              text = "# a comment\n"
									"\n"
									"quest hawk_tales            # trailing comment\n"
									"  title:      Hawk's Tales\n"
									"  giver:      40\n"
									"  region:     Moonshade\n"
									"  heard:      flag(1555) or flag(1556)    # source: foo\n"
									"  started:    flag(1555)\n"
									"  completed:  flag(1557)\n"
									"  failed:     npcflag(40, 4) and not flag(1557)\n"
									"  text.known:     Hawk tells tales.\n"
									"  text.started:   Listen to them.\n"
									"  text.completed: All heard.\n"
									"  text.failed:    Hawk is dead.\n"
									"  step: flag(1555) => Hear the second tale\n"
									"  step: flag(1556) => Hear the third tale\n"
									"  final.completed: Heard all three tales\n"
									"  final.failed:    Hawk died\n"
									"\n"
									"quest other\n"
									"  title: Other\n";
	std::vector<std::string> errors;
	int                      added = 0;
	Quest_defs               defs  = load(text, errors, &added);
	CHECK(errors.empty());
	CHECK(added == 2);
	CHECK(defs.quests().size() == 2);
	const Quest_def* q = defs.find("hawk_tales");
	CHECK(q != nullptr);
	if (!q) {
		return;
	}
	CHECK(q->title == "Hawk's Tales");
	CHECK(q->giver == 40);
	CHECK(q->region == "Moonshade");
	CHECK(q->heard && q->started && q->completed && q->failed);
	CHECK(q->text_known == "Hawk tells tales.");
	CHECK(q->text_failed == "Hawk is dead.");
	CHECK(q->steps.size() == 2);
	CHECK(q->steps[1].text == "Hear the third tale");
	CHECK(q->final_completed == "Heard all three tales");
	CHECK(q->final_failed == "Hawk died");
	CHECK(q->line == 3);
	const Quest_def* o = defs.find("other");
	CHECK(o && o->giver == -1 && o->region.empty() && !o->heard && !o->started);
	CHECK(defs.find("nope") == nullptr);
	// Steps: the last true one is current.
	Fake_world w;
	CHECK(q->current_step(w) == -1);
	w.flags[1555] = 1;
	CHECK(q->current_step(w) == 0);
	w.flags[1556] = 1;
	CHECK(q->current_step(w) == 1);
	w.flags[1555] = 0;    // The last true one still wins.
	CHECK(q->current_step(w) == 1);
}

static void test_defs_formats() {
	std::vector<std::string> errors;
	// CRLF, BOM, tabs, hex giver, case-insensitive keys.
	Quest_defs defs
			= load("\xEF\xBB\xBF"
				   "quest a\r\n\tTitle:\tA\r\n\tgiver: 0x28\r\n",
				   errors);
	CHECK(errors.empty());
	const Quest_def* q = defs.find("a");
	CHECK(q && q->title == "A" && q->giver == 40);
	// Decimal giver with a leading zero is decimal, not octal.
	errors.clear();
	defs = load("quest o\n title: O\n giver: 010\n", errors);
	CHECK(errors.empty() && defs.find("o") && defs.find("o")->giver == 10);
	// Continuation lines join with one space.
	errors.clear();
	defs
			= load("quest b\n"
				   "  title: Long\n"
				   "  text.known: First part\n"
				   "      + second part\n"
				   "\t+ third part\n"
				   "  started: flag(1)\n"
				   "      + or flag(2)\n"
				   "  step: flag(1) => Step\n"
				   "      + one\n",
				   errors);
	CHECK(errors.empty());
	q = defs.find("b");
	CHECK(q && q->text_known == "First part second part third part");
	CHECK(q && q->started);
	Fake_world w;
	w.flags[2] = 1;
	CHECK(q && q->started->truth(w));
	CHECK(q && q->steps.size() == 1 && q->steps[0].text == "Step one");
	// A comment line inside a continuation does not break it. '\#' is a literal '#'.
	errors.clear();
	defs
			= load("quest c\n"
				   "  title: Hash \\# sign\n"
				   "  text.known: one\n"
				   "  # note\n"
				   "      + two\n",
				   errors);
	CHECK(errors.empty());
	q = defs.find("c");
	CHECK(q && q->title == "Hash # sign" && q->text_known == "one two");
	// Colon in text is kept.
	errors.clear();
	defs = load("quest d\n title: D\n text.known: Note: be careful\n", errors);
	q    = defs.find("d");
	CHECK(errors.empty() && q && q->text_known == "Note: be careful");
	// The last line without a newline still counts.
	errors.clear();
	defs = load("quest e\n title: E", errors);
	CHECK(errors.empty() && defs.find("e"));
}

static void test_fallback_text() {
	std::vector<std::string> errors;
	Quest_defs               defs
			= load("quest a\n title: A\n text.known: K\n"
				   "quest b\n title: B\n text.known: K\n text.started: S\n"
				   "quest c\n title: C\n text.known: K\n text.completed: C\n"
				   "quest d\n title: D\n text.known: K\n text.started: S\n text.failed: F\n",
				   errors);
	CHECK(errors.empty());
	const Quest_def* a = defs.find("a");
	const Quest_def* b = defs.find("b");
	const Quest_def* c = defs.find("c");
	const Quest_def* d = defs.find("d");
	CHECK(a && b && c && d);
	if (!(a && b && c && d)) {
		return;
	}
	CHECK(a->text_for(Quest_status::unknown).empty());
	CHECK(a->text_for(Quest_status::known) == "K");
	CHECK(a->text_for(Quest_status::started) == "K");
	CHECK(a->text_for(Quest_status::completed) == "K");
	CHECK(a->text_for(Quest_status::failed) == "K");
	CHECK(b->text_for(Quest_status::started) == "S");
	CHECK(b->text_for(Quest_status::completed) == "S");
	CHECK(b->text_for(Quest_status::failed) == "S");
	CHECK(c->text_for(Quest_status::started) == "K");
	CHECK(c->text_for(Quest_status::completed) == "C");
	CHECK(c->text_for(Quest_status::failed) == "K");
	CHECK(d->text_for(Quest_status::completed) == "S");
	CHECK(d->text_for(Quest_status::failed) == "F");
}

static void test_defs_errors() {
	std::vector<std::string> errors;
	int                      added = 0;
	// A bad expression skips only that quest, with file and line.
	Quest_defs defs
			= load("quest good1\n title: G1\n"
				   "quest broken\n title: B\n started: flag(\n completed: flag(1)\n"
				   "quest good2\n title: G2\n",
				   errors, &added);
	CHECK(added == 2);
	CHECK(defs.find("good1") && defs.find("good2") && !defs.find("broken"));
	CHECK(errors.size() == 1);
	CHECK(errors.size() == 1 && errors[0].rfind("t.txt:5: ", 0) == 0);
	// Each kind of problem skips its quest and keeps the others.
	const char* bads[] = {
			"quest x\n title: X\n giver: abc\n",
			"quest x\n title: X\n giver: -3\n",
			"quest x\n title: X\n frobnicate: 1\n",
			"quest x\n title: X\n title: Y\n",
			"quest x\n started: flag(1)\n",    // no title
			"quest X\n title: X\n",            // bad id
			"quest\n title: X\n",              // no id
			"quest has space\n title: X\n",
			"quest x\n title: X\n step: flag(1) Missing arrow\n",
			"quest x\n title: X\n step: flag( => Text\n",
			"quest x\n title: X\n no colon here\n",
			"quest x\n + stray continuation\n title: X\n",
	};
	for (const char* b : bads) {
		errors.clear();
		defs = load(std::string(b) + "quest ok\n title: OK\n", errors, &added);
		CHECK(!errors.empty());
		CHECK(!defs.find("x"));
		CHECK(defs.find("ok") != nullptr);
		CHECK(added == 1);
	}
	// Text before any quest is reported and ignored.
	errors.clear();
	defs = load("title: lost\nquest ok\n title: OK\n", errors, &added);
	CHECK(errors.size() == 1 && defs.find("ok") && added == 1);
	errors.clear();
	defs = load("  + lost continuation\nquest ok\n title: OK\n", errors, &added);
	CHECK(errors.size() == 1 && defs.find("ok"));
}

static void test_duplicate_ids() {
	std::vector<std::string> errors;
	Quest_defs               defs;
	defs.parse_text("quest a\n title: First\nquest b\n title: B\n", "one.txt", errors);
	defs.parse_text("quest a\n title: Second\n giver: 5\n", "two.txt", errors);
	CHECK(errors.empty());
	CHECK(defs.quests().size() == 2);
	const Quest_def* a = defs.find("a");
	CHECK(a && a->title == "Second" && a->giver == 5);
	// Replaced in place: order is kept.
	CHECK(defs.quests()[0].id == "a" && defs.quests()[1].id == "b");
	// Duplicate inside one file: later wins.
	errors.clear();
	Quest_defs d2 = load("quest a\n title: One\nquest a\n title: Two\n", errors);
	CHECK(d2.quests().size() == 1 && d2.find("a")->title == "Two");
	// A bad later block does not replace a good earlier one.
	errors.clear();
	defs.parse_text("quest a\n title: Third\n started: flag(\n", "three.txt", errors);
	CHECK(errors.size() == 1 && defs.find("a")->title == "Second");
	defs.clear();
	CHECK(defs.quests().empty());
}

static void test_empty_file() {
	std::vector<std::string> errors;
	int                      added = -1;
	Quest_defs               defs  = load("", errors, &added);
	CHECK(errors.empty() && added == 0 && defs.quests().empty());
	defs = load("\n\n# only comments\n   \n", errors, &added);
	CHECK(errors.empty() && added == 0 && defs.quests().empty());
	Quest_state st;
	Fake_world  w;
	CHECK(st.evaluate(defs, w, 1) == 0);
	CHECK(st.entries().empty() && st.to_text().empty());
}

// A small file used by the state tests.
static Quest_defs state_defs() {
	std::vector<std::string> errors;
	Quest_defs               defs
			= load("quest q\n title: Q\n heard: flag(1)\n started: flag(2)\n completed: flag(3)\n failed: flag(4)\n"
				   "quest always\n title: Always\n started: flag(2)\n"
				   "quest hidden\n title: Hidden\n heard: flag(9)\n",
				   errors);
	CHECK(errors.empty());
	return defs;
}

static void test_state_rise() {
	Quest_defs  defs = state_defs();
	Quest_state st;
	Fake_world  w;
	// Nothing true: 'always' has no heard, so it is known from the start.
	CHECK(st.evaluate(defs, w, 1) == 1);
	CHECK(st.status("always") == Quest_status::known);
	CHECK(st.status("q") == Quest_status::unknown);
	CHECK(st.status("hidden") == Quest_status::unknown);
	CHECK(st.find("q") == nullptr);
	const Quest_entry* e = st.find("always");
	CHECK(e && e->day == 1 && e->seq == 1);
	// Evaluating again with nothing new changes nothing.
	CHECK(st.evaluate(defs, w, 2) == 0);
	CHECK(st.find("always")->day == 1 && st.find("always")->seq == 1);
	// Heard.
	w.flags[1] = 1;
	CHECK(st.evaluate(defs, w, 3) == 1);
	CHECK(st.status("q") == Quest_status::known);
	CHECK(st.find("q")->day == 3 && st.find("q")->seq == 2);
	// Started; 'always' starts too, both change.
	w.flags[2] = 1;
	CHECK(st.evaluate(defs, w, 4) == 2);
	CHECK(st.status("q") == Quest_status::started && st.status("always") == Quest_status::started);
	CHECK(st.find("q")->day == 4);
	CHECK(st.find("q")->seq != st.find("always")->seq);
	CHECK(st.last_seq() == 4);
	// Jump straight over states: a quest never seen before can start directly.
	w.flags[9] = 1;
	CHECK(st.evaluate(defs, w, 5) == 1);
	CHECK(st.status("hidden") == Quest_status::known);
	// Completed.
	w.flags[3] = 1;
	CHECK(st.evaluate(defs, w, 6) == 1);
	CHECK(st.status("q") == Quest_status::completed);
	CHECK(st.find("q")->day == 6);
}

static void test_state_monotone() {
	Quest_defs  defs = state_defs();
	Quest_state st;
	Fake_world  w;
	w.flags[1] = 1;
	w.flags[2] = 1;
	st.evaluate(defs, w, 1);
	CHECK(st.status("q") == Quest_status::started);
	// A flag cleared later does not regress the quest.
	w.flags[2] = 0;
	w.flags[1] = 0;
	CHECK(st.evaluate(defs, w, 2) == 0);
	CHECK(st.status("q") == Quest_status::started);
	CHECK(st.find("q")->day == 1);
	// Terminal state, then the flag clears: stays.
	w.flags[3] = 1;
	st.evaluate(defs, w, 3);
	CHECK(st.status("q") == Quest_status::completed);
	w.flags[3] = 0;
	st.evaluate(defs, w, 4);
	CHECK(st.status("q") == Quest_status::completed);
	// A second terminal is ignored; the first wins.
	w.flags[4]   = 1;
	unsigned seq = st.last_seq();
	CHECK(st.evaluate(defs, w, 5) == 0);
	CHECK(st.status("q") == Quest_status::completed);
	CHECK(st.find("q")->day == 3 && st.last_seq() == seq);
	// The other way round: failed first, then completed is ignored.
	Quest_state st2;
	Fake_world  w2;
	w2.flags[4] = 1;
	st2.evaluate(defs, w2, 1);
	CHECK(st2.status("q") == Quest_status::failed);
	w2.flags[3] = 1;
	st2.evaluate(defs, w2, 2);
	CHECK(st2.status("q") == Quest_status::failed);
	// Both true on the same pass: completed is asked first and wins.
	Quest_state st3;
	Fake_world  w3;
	w3.flags[3] = 1;
	w3.flags[4] = 1;
	st3.evaluate(defs, w3, 1);
	CHECK(st3.status("q") == Quest_status::completed);
	// A terminal quest is not asked anything again.
	Quest_state st4;
	Fake_world  w4;
	w4.flags[3] = 1;
	st4.evaluate(defs, w4, 1);
	w4.calls = 0;
	st4.evaluate(defs, w4, 2);
	CHECK(w4.calls == 2);    // only 'always' (started) and 'hidden' (heard)
}

static void test_state_file() {
	Quest_defs  defs = state_defs();
	Quest_state st;
	Fake_world  w;
	w.flags[1] = 1;
	w.flags[3] = 1;
	st.evaluate(defs, w, 12);
	std::string text = st.to_text();
	CHECK(text.find("q|completed|12|") == 0);
	// Round trip keeps state, day and sequence.
	Quest_state              back;
	std::vector<std::string> errors;
	CHECK(back.read_text(text, &errors) == 2);
	CHECK(errors.empty());
	CHECK(back.status("q") == Quest_status::completed && back.find("q")->day == 12);
	CHECK(back.find("q")->seq == st.find("q")->seq);
	CHECK(back.last_seq() == st.last_seq());
	CHECK(back.to_text() == text);
	// New changes continue the sequence.
	w.flags[9] = 1;
	back.evaluate(defs, w, 13);
	CHECK(back.find("hidden")->seq == st.last_seq() + 1);
	// Unknown ids are kept as-is.
	Quest_state keep;
	keep.read_text("gone_quest|started|5|9\nq|known|7|2\n");
	keep.evaluate(defs, w, 20);
	CHECK(keep.status("gone_quest") == Quest_status::started);
	CHECK(keep.to_text().find("gone_quest|started|5|9\n") != std::string::npos);
	// A day of -1 survives (state derived without a known day).
	Quest_state nod;
	Quest_state fresh;
	fresh.evaluate(defs, w, -1);
	CHECK(fresh.find("q")->day == -1);
	CHECK(nod.read_text(fresh.to_text()) == static_cast<int>(fresh.entries().size()));
	CHECK(nod.find("q")->day == -1);
	// Bad lines are skipped, good ones kept.
	Quest_state rough;
	errors.clear();
	int n = rough.read_text(
			"good|started|3|1\n"
			"\n"
			"no_bars\n"
			"a|b|c\n"
			"x|flying|3|1\n"
			"y|known|abc|1\n"
			"z|known|3|-4\n"
			"good|completed|9|2\n"    // repeated id
			"|known|1|1\n"
			"fine|failed|4|7\r\n",
			&errors);
	CHECK(n == 2);
	CHECK(errors.size() == 7);
	CHECK(rough.status("good") == Quest_status::started);
	CHECK(rough.status("fine") == Quest_status::failed && rough.last_seq() == 7);
	// Comment lines are ignored.
	CHECK(rough.read_text("# quest journal log\nfine|known|1|1\n") == 1 && rough.status("fine") == Quest_status::known);
	// Empty and missing file text.
	CHECK(rough.read_text("") == 0 && rough.entries().empty() && rough.last_seq() == 0);
	// clear().
	st.clear();
	CHECK(st.entries().empty() && st.last_seq() == 0);
}

static void test_status_names() {
	for (Quest_status s : {Quest_status::known, Quest_status::started, Quest_status::completed, Quest_status::failed}) {
		Quest_status back = Quest_status::unknown;
		CHECK(quest_status_from_name(quest_status_name(s), back) && back == s);
	}
	Quest_status x;
	CHECK(!quest_status_from_name("unknown", x));
	CHECK(!quest_status_from_name("", x));
	CHECK(quest_status_terminal(Quest_status::completed) && quest_status_terminal(Quest_status::failed));
	CHECK(!quest_status_terminal(Quest_status::started));
}

static void run(const char* name, void (*fn)()) {
	const int before = failed;
	fn();
	std::cout << (failed == before ? "ok   " : "FAIL ") << name << std::endl;
}

static void test_kind() {
	std::vector<std::string> errors;
	Quest_defs d = load("quest a\n title: A\n kind: main\nquest b\n title: B\n kind: side\nquest c\n title: C\n", errors);
	CHECK(errors.empty());
	CHECK(d.find("a") && d.find("a")->main);
	CHECK(d.find("b") && !d.find("b")->main);
	CHECK(d.find("c") && !d.find("c")->main);    // Missing = side quest.
	errors.clear();
	Quest_defs bad = load("quest a\n title: A\n kind: story\n", errors);
	CHECK(errors.size() == 1 && bad.quests().empty());
}

int main() {
	run("operators", test_operators);
	run("precedence", test_precedence);
	run("calls (flag, npcflag, have, static)", test_calls);
	run("short circuit", test_short_circuit);
	run("malformed expressions", test_malformed);
	run("quest file: basic block", test_defs_basic);
	run("quest file: formats and continuation lines", test_defs_formats);
	run("quest file: fallback text chain", test_fallback_text);
	run("quest file: per-quest errors", test_defs_errors);
	run("quest file: duplicate ids", test_duplicate_ids);
	run("quest file: empty file", test_empty_file);
	run("quest file: kind main or side", test_kind);
	run("state: rises and records day and sequence", test_state_rise);
	run("state: monotone, first terminal wins", test_state_monotone);
	run("state: save file round trip and bad lines", test_state_file);
	run("state: names", test_status_names);
	std::cout << passed << " passed, " << failed << " failed" << std::endl;
	return failed == 0 ? 0 : 1;
}
