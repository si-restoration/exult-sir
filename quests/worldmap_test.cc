/*
 *  Tests for the world map's explored-area store, the fog compositor and the
 *  quest_places.txt reader. No game files, no window.
 *  Build and run:  make -C quests check
 *  Optional: worldmap_test --file PATH  parses a real quest_places.txt, prints
 *  its counts and exits non-zero on any parse error.
 */
#include "quest_defs.h"
#include "quest_state.h"
#include "worldmap_art.h"
#include "worldmap_geo.h"
#include "worldmap_places.h"
#include "worldmap_poi.h"
#include "worldmap_store.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <map>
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

class Fake_world : public Quest_world {
public:
	std::map<int, int> flags;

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
};

// ---------------------------------------------------------------- store

static World_geo nogeo;    // Not valid: the cheat map layout, no border.

static void test_disc() {
	World_store s;
	CHECK(s.empty());
	// Radius 2 gives a rounded disc of 21 chunks.
	CHECK(s.reveal_disc(0, 100, 100, 2) == 21);
	CHECK(s.revealed_count(0) == 21);
	CHECK(s.revealed(0, 100, 100) && s.revealed(0, 102, 101));
	CHECK(!s.revealed(0, 102, 102) && !s.revealed(0, 103, 100));
	CHECK(!s.revealed(1, 100, 100));
	CHECK(!s.empty());
	CHECK(s.reveal_disc(0, 100, 100, 2) == 0);    // Idempotent.
	CHECK(s.revealed_count(0) == 21);
	// Corners and edges write nothing out of range.
	World_store c;
	CHECK(c.reveal_disc(0, 0, 0, 2) == 8);
	CHECK(c.revealed(0, 0, 0) && c.revealed(0, 2, 1) && c.revealed(0, 1, 2));
	CHECK(c.reveal_disc(0, 191, 191, 2) == 8);
	CHECK(c.revealed(0, 191, 191) && c.revealed(0, 190, 189));
	World_store off;    // Entirely off the map: nothing, and no grid kept.
	CHECK(off.reveal_disc(0, -50, 300, 2) == 0);
	CHECK(off.empty());
	CHECK(!off.revealed(0, -1, 0) && !off.revealed(0, 0, 192));
	CHECK(off.reveal_disc(-1, 5, 5, 2) == 0);
}

static void test_rect() {
	World_store s;
	CHECK(s.reveal_rect_tiles(0, 0, 0, 31, 15) == 2);    // Chunks 0..1 x 0.
	CHECK(s.revealed(0, 0, 0) && s.revealed(0, 1, 0) && !s.revealed(0, 2, 0) && !s.revealed(0, 0, 1));
	// Corners in any order; tile 16 is the next chunk down.
	CHECK(s.reveal_rect_tiles(0, 47, 16, 32, 0) == 2);    // Chunk column 2, rows 0..1.
	CHECK(s.revealed(0, 2, 0) && s.revealed(0, 2, 1));
	World_store t;    // Clamped to the map.
	CHECK(t.reveal_rect_tiles(0, -100, -100, 5, 5) == 1);
	CHECK(t.reveal_rect_tiles(0, 3000, 3000, 9000, 9000) == 25);    // Chunks 187..191 squared.
	CHECK(t.revealed(0, 191, 191) && !t.revealed(0, 186, 191));
	World_store w;    // The whole map.
	CHECK(w.reveal_rect_tiles(0, 0, 0, 3071, 3071) == 192 * 192);
	CHECK(w.revealed_count(0) == 192 * 192);
	CHECK(w.reveal_rect_tiles(0, 0, 0, 99999, 99999) == 0);
	World_store o;    // Fully outside.
	CHECK(o.reveal_rect_tiles(0, 4000, 4000, 5000, 5000) == 0);
	CHECK(o.empty());
}

static void test_places_pins() {
	World_store s;
	CHECK(!s.visited("Fawn"));
	CHECK(s.visit_place("Fawn"));
	CHECK(!s.visit_place("Fawn"));
	CHECK(s.visited("Fawn"));
	CHECK(!s.visit_place(""));
	CHECK(!s.empty());
	CHECK(s.add_pin(0, 10, 20, "Camp") == 0);
	CHECK(s.add_pin(0, 30, 40, "Two\nlines") == 1);
	CHECK(s.pins().size() == 2 && s.pins()[1].label == "Two lines");
	CHECK(!s.remove_pin(5) && !s.remove_pin(-1));
	CHECK(s.remove_pin(0));
	CHECK(s.pins().size() == 1 && s.pins()[0].label == "Two lines");
	s.clear();
	CHECK(s.empty());
}

static void test_roundtrip() {
	World_store s;
	s.reveal_disc(0, 100, 100, 2);
	s.reveal_disc(1, 5, 7, 1);
	s.visit_place("Moonshade");
	s.visit_place("Sleeping Bull");
	s.add_pin(0, 1100, 2200, "Harbour at dusk");
	s.add_pin(1, 3, 4, "x");
	const std::string a = s.to_text();
	CHECK(a.compare(0, 11, "worldmap 1\n") == 0);
	World_store              r;
	std::vector<std::string> errs;
	r.read_text(a, &errs);
	CHECK(errs.empty());
	CHECK(r.to_text() == a);    // Byte-identical second write.
	CHECK(r.revealed_count(0) == 21 && r.revealed(0, 100, 100) && r.revealed(1, 5, 7));
	CHECK(r.visited("Moonshade") && r.visited("Sleeping Bull"));
	CHECK(r.pins().size() == 2 && r.pins()[0].label == "Harbour at dusk" && r.pins()[0].tx == 1100 && r.pins()[1].map == 1);
	World_store e;
	CHECK(e.to_text() == "worldmap 1\n");
	// Garbage lines are skipped and reported; the rest load.
	const std::string g = "worldmap 1\nnonsense here\nplace Fawn\nmap 0 zz\npin a b\n\n# note\npin 0 5 6 Ok\nmap 3 12\n";
	World_store       h;
	errs.clear();
	const int n = h.read_text(g, &errs);
	CHECK(errs.size() == 4);
	CHECK(n == 3);
	CHECK(h.visited("Fawn") && h.pins().size() == 1 && h.pins()[0].label == "Ok");
	CHECK(h.revealed_count(0) == 0 && h.revealed_count(3) == 0);
	h.read_text("worldmap 1\n", nullptr);    // Reading replaces.
	CHECK(h.empty());
}

static void test_track() {
	World_store s;
	CHECK(s.tracked_quest().empty() && s.empty());
	// Nothing tracked: no "track" line, so a save is as it was before tracking existed.
	s.visit_place("Fawn");
	CHECK(s.to_text().find("track") == std::string::npos);
	s.set_tracked("ledger");
	CHECK(s.tracked_quest() == "ledger" && !s.empty());
	const std::string a = s.to_text();
	CHECK(a.size() > 6 && a.compare(a.size() - 13, 13, "track ledger\n") == 0);
	World_store              r;
	std::vector<std::string> errs;
	r.read_text(a, &errs);
	CHECK(errs.empty() && r.tracked_quest() == "ledger" && r.to_text() == a);
	// Only a tracked quest: not empty, so it is saved.
	World_store t;
	t.set_tracked("a\nb ");
	CHECK(t.tracked_quest() == "a b" && !t.empty());
	t.set_tracked("");
	CHECK(t.empty() && t.to_text() == "worldmap 1\n");
	// A save without the line (older saves) reads as nothing tracked; reading replaces; a bare "track" is reported.
	r.read_text("worldmap 1\nplace Fawn\n", &errs);
	CHECK(r.tracked_quest().empty());
	errs.clear();
	r.read_text("worldmap 1\ntrack\n", &errs);
	CHECK(errs.size() == 1 && r.tracked_quest().empty());
	r.set_tracked("x");
	r.clear();
	CHECK(r.tracked_quest().empty() && r.empty());
}

static void test_fog() {
	// 192x192 backdrop with no border: one pixel is one chunk.
	std::vector<uint8_t> back(192 * 192, 7);
	World_store          s;
	s.reveal_disc(0, 10, 10, 0);
	std::vector<uint8_t> out;
	compose_fog(back.data(), 192, 192, 0, s, 0, 200, out);
	CHECK(out.size() == 192u * 192u);
	CHECK(out[10 * 192 + 10] == 7);
	CHECK(out[10 * 192 + 11] == 200 && out[11 * 192 + 10] == 200 && out[0] == 200);
	// With the cheat map's border of 2 the picture is 196 wide.
	std::vector<uint8_t> back2(196 * 196, 9);
	compose_fog(back2.data(), 196, 196, 2, s, 0, 255, out);
	CHECK(out[12 * 196 + 12] == 9);    // Pixel 12 = chunk 10.
	CHECK(out[12 * 196 + 13] == 255 && out[0] == 255 && out[195 * 196 + 195] == 255);
	// Null backdrop: revealed pixels are index 0. Nothing revealed: all fog.
	compose_fog(nullptr, 192, 192, 0, s, 0, 200, out);
	CHECK(out[10 * 192 + 10] == 0 && out[0] == 200);
	{    // clear() forgets the last surface tile of the previous game.
		World_store cs;
		int         sx = 0, sy = 0;
		cs.set_surface(40, 50);
		CHECK(cs.surface(sx, sy) && sx == 40 && sy == 50);
		cs.clear();
		CHECK(!cs.surface(sx, sy));
	}
	{    // show_all lifts the fog and marks every place visited, without recording anything.
		World_store sa;
		sa.reveal_disc(0, 10, 10, 1);
		sa.visit_place("Monitor");
		const std::string before = sa.to_text();
		const int         count  = sa.revealed_count(0);
		CHECK(!sa.revealed(0, 100, 100) && !sa.visited("Fawn"));
		sa.set_show_all(true);
		CHECK(sa.revealed(0, 100, 100) && sa.revealed(3, 0, 191) && !sa.revealed(0, -1, 5) && !sa.revealed(0, 192, 0));
		CHECK(sa.visited("Fawn"));
		CHECK(sa.to_text() == before && sa.revealed_count(0) == count);    // Nothing recorded.
		std::vector<uint8_t> all(192 * 192, 5), fogged;
		compose_fog(all.data(), 192, 192, 0, sa, 0, 200, fogged);
		CHECK(std::all_of(fogged.begin(), fogged.end(), [](uint8_t v) {
			return v == 5;
		}));
		sa.set_show_all(false);
		CHECK(!sa.revealed(0, 100, 100) && !sa.visited("Fawn") && sa.visited("Monitor") && sa.to_text() == before);
	}
	World_store none;
	compose_fog(back.data(), 192, 192, 0, none, 0, 200, out);
	CHECK(std::all_of(out.begin(), out.end(), [](uint8_t v) {
		return v == 200;
	}));
	// Another map's reveal does not show.
	compose_fog(back.data(), 192, 192, 0, s, 1, 200, out);
	CHECK(out[10 * 192 + 10] == 200);
	// Veil: the land shows on a checkerboard of the fogged pixels; nothing revealed still has fog on the other half.
	compose_fog(back.data(), 192, 192, 0, none, 0, 200, out, true);
	CHECK(out[0] == 7 && out[1] == 200 && out[192] == 200 && out[193] == 7);
	compose_fog(nullptr, 192, 192, 0, none, 0, 200, out, true);
	CHECK(std::all_of(out.begin(), out.end(), [](uint8_t v) {
		return v == 200;
	}));
	// A degenerate picture gives an empty or zero output without a crash.
	compose_fog(back.data(), 4, 4, 2, s, 0, 200, out);
	CHECK(out.size() == 16);
}

// ---------------------------------------------------------------- art
static Art_palette test_palette() {
	// 6x6x6 colour cube in 0-215, greys after it.
	Art_palette pal;
	for (int i = 0; i < 216; i++) {
		pal.rgb[i] = (uint32_t(i / 36 * 51) << 16) | (uint32_t(i / 6 % 6 * 51) << 8) | uint32_t(i % 6 * 51);
	}
	for (int i = 216; i < 224; i++) {
		const uint32_t g = uint32_t((i - 216) * 36);
		pal.rgb[i]       = (g << 16) | (g << 8) | g;
	}
	return pal;
}

static void test_art() {
	const Art_palette pal = test_palette();
	const int         n   = 192;
	// A picture with a gradient (varied luminance) and a transparent corner pixel.
	std::vector<uint8_t> pic(size_t(n) * n);
	for (int y = 0; y < n; y++) {
		for (int x = 0; x < n; x++) {
			pic[size_t(y) * n + x] = uint8_t(216 + (x / 8 + y / 8) % 8);
		}
	}
	pic[0] = 255;
	std::vector<uint8_t> cl;
	std::vector<uint8_t> en;
	std::vector<uint8_t> mo;
	std::vector<uint8_t> mo2;
	grade_backdrop(pic.data(), n, n, pal, Art_style::classic, cl);
	grade_backdrop(pic.data(), n, n, pal, Art_style::enhanced, en);
	grade_backdrop(pic.data(), n, n, pal, Art_style::modern, mo);
	grade_backdrop(pic.data(), n, n, pal, Art_style::modern, mo2);
	CHECK(cl == pic);                           // Classic is the ungraded picture.
	CHECK(en != cl && mo != cl && en != mo);    // The three look different.
	CHECK(mo == mo2);                           // Deterministic.
	CHECK(en[0] == 255 && mo[0] == 255);        // Transparent stays transparent.
	CHECK(en.size() == pic.size() && mo.size() == pic.size());
	// The graded pictures stay out of the cycling colours.
	CHECK(std::all_of(mo.begin() + 1, mo.end(), [](uint8_t v) {
		return v < Art_palette::usable;
	}));
	// Warm for Enhanced (more red than blue over the picture), cool for Modern (more blue than red).
	long warm = 0;
	long cool = 0;
	for (size_t i = 1; i < pic.size(); i++) {
		warm += long((pal.rgb[en[i]] >> 16) & 0xff) - long(pal.rgb[en[i]] & 0xff);
		cool += long((pal.rgb[mo[i]] >> 16) & 0xff) - long(pal.rgb[mo[i]] & 0xff);
	}
	CHECK(warm > 0);
	CHECK(cool < 0);
	grade_backdrop(nullptr, n, n, pal, Art_style::modern, mo);
	CHECK(mo.size() == size_t(n) * n);
	// Fog: a disc of 21 chunks around (96, 96) is revealed.
	World_store s;
	s.reveal_disc(0, 96, 96, 20);
	const int            ss      = 3;
	const uint8_t        fog_idx = 200;
	std::vector<uint8_t> other(pic.size());    // A different picture under the same mask.
	for (size_t i = 0; i < other.size(); i++) {
		other[i] = uint8_t(i % 7);
	}
	for (Art_style st : {Art_style::classic, Art_style::enhanced, Art_style::modern}) {
		std::vector<uint8_t> a;
		std::vector<uint8_t> b;
		std::vector<uint8_t> a2;
		std::vector<uint8_t> graded;
		std::vector<uint8_t> graded_other;
		grade_backdrop(pic.data(), n, n, pal, st, graded);
		grade_backdrop(other.data(), n, n, pal, st, graded_other);
		compose_fog_soft(graded.data(), n, n, nogeo, s, 0, st, pal, fog_idx, ss, 1, a);
		compose_fog_soft(graded.data(), n, n, nogeo, s, 0, st, pal, fog_idx, ss, 1, a2);
		compose_fog_soft(graded_other.data(), n, n, nogeo, s, 0, st, pal, fog_idx, ss, 1, b);
		CHECK(a.size() == size_t(n * ss) * size_t(n * ss));
		CHECK(a == a2);    // Deterministic.
		{
			// A newly explored patch composed again over its rectangle only gives the whole pass's image.
			World_store s2 = s;
			s2.reveal_disc(0, 150, 40, 4);
			std::vector<uint8_t> whole;
			compose_fog_soft(graded.data(), n, n, nogeo, s2, 0, st, pal, fog_idx, ss, 1, whole);
			std::vector<uint8_t> part(a);
			compose_fog_soft_rect(graded.data(), n, n, nogeo, s2, 0, st, pal, fog_idx, ss, 1, 140, 30, 21, 21, part);
			CHECK(part == whole);
			CHECK(part != a);
		}
		// Unexplored pixels never carry a backdrop pixel: the picture under them does not change them.
		int unexplored = 0;
		int differ     = 0;
		int soft       = 0;
		for (int y = 0; y < n * ss; y++) {
			for (int x = 0; x < n * ss; x++) {
				const int  cx  = x / ss;
				const int  cy  = y / ss;
				const bool lit = s.revealed(0, cx, cy);
				if (!lit) {
					unexplored++;
					differ += a[size_t(y) * n * ss + x] != b[size_t(y) * n * ss + x] ? 1 : 0;
					if (st == Art_style::classic) {
						differ += a[size_t(y) * n * ss + x] != fog_idx ? 1 : 0;
					}
				}
			}
		}
		CHECK(unexplored > 0 && differ == 0);
		// The deep interior is the graded picture, the edge has pixels that are neither land nor fog.
		CHECK(a[size_t(96 * ss + 1) * n * ss + 96 * ss + 1] == graded[size_t(96) * n + 96]);
		for (int x = 0; x < n * ss; x++) {
			const int  cx   = x / ss;
			const int  y    = 96 * ss;
			const bool edge = s.revealed(0, cx, 96) && (!s.revealed(0, cx - 1, 96) || !s.revealed(0, cx + 1, 96));
			if (edge && a[size_t(y) * n * ss + x] != graded[size_t(96) * n + cx]) {
				soft++;
			}
		}
		CHECK(soft > 0);
	}
	// Nothing revealed: all fog and no backdrop; a null picture and a degenerate size do not crash.
	World_store          none;
	std::vector<uint8_t> out;
	compose_fog_soft(pic.data(), n, n, nogeo, none, 0, Art_style::classic, pal, fog_idx, ss, 1, out);
	CHECK(std::all_of(out.begin(), out.end(), [](uint8_t v) {
		return v == fog_idx;
	}));
	compose_fog_soft(nullptr, n, n, nogeo, s, 0, Art_style::modern, pal, fog_idx, ss, 1, out);
	CHECK(out.size() == size_t(n * ss) * size_t(n * ss));
	World_geo border2;
	border2.legacy_border = 2;
	compose_fog_soft(pic.data(), 4, 4, border2, s, 0, Art_style::modern, pal, fog_idx, ss, 1, out);
	CHECK(out.size() == 16u * 9u);
}

// ---------------------------------------------------------------- places

static std::string slurp(const std::string& path) {
	std::ifstream      f(path);
	std::ostringstream o;
	o << f.rdbuf();
	return o.str();
}

static std::string src_dir() {
	const char* d = std::getenv("srcdir");
	return d ? d : ".";
}

static int file_report(const char* path) {
	World_places             p;
	std::vector<std::string> errs;
	std::ifstream            in(path);
	if (!in) {
		std::cerr << "cannot open " << path << '\n';
		return 2;
	}
	p.parse(in, path, errs);
	for (const auto& e : errs) {
		std::cout << e << '\n';
	}
	std::cout << "places " << p.rows().size() << " regions " << p.regions().size() << " unplaced " << p.unplaced().size()
			  << " errors " << errs.size() << '\n';
	return errs.empty() ? 0 : 1;
}

static int shown(const std::vector<const Place_row*>& v, const std::string& quest) {
	int n = 0;
	for (const Place_row* r : v) {
		n += r->quest == quest ? 1 : 0;
	}
	return n;
}

static bool shows_stage(const std::vector<const Place_row*>& v, const std::string& quest, Place_stage st, int step = 0) {
	for (const Place_row* r : v) {
		if (r->quest == quest && r->stage == st && (st != Place_stage::step || r->step_no == step)) {
			return true;
		}
	}
	return false;
}

static void test_places() {
	Quest_defs               defs;
	std::vector<std::string> errs;
	defs.parse_text(slurp(src_dir() + "/mui/quests.txt"), "quests.txt", errs);
	CHECK(errs.empty() && defs.quests().size() == 5);
	World_places places;
	errs.clear();
	const int n = places.parse_text(slurp(src_dir() + "/mui/quest_places.txt"), "quest_places.txt", errs);
	CHECK(errs.size() == 1);    // The deliberately malformed line.
	CHECK(!errs.empty() && errs[0].find("quest_places.txt:14:") == 0);
	CHECK(n == 10 + 6 + 1 + 3);
	CHECK(places.rows().size() == 10 && places.regions().size() == 6 && places.unplaced().size() == 1);
	CHECK(places.poi_edits().size() == 3 && places.poi_edits()[0].hide && places.poi_edits()[2].has_kind);
	CHECK(places.rows()[3].stage == Place_stage::step && places.rows()[3].step_no == 2);
	CHECK(places.rows()[5].hide_when != nullptr && places.rows()[0].hide_when == nullptr);
	CHECK(places.unplaced()[0].quest == "oar");

	Fake_world  w;
	Quest_state st;
	auto        eval = [&]() {
        st.evaluate(defs, w, 1);
        return visible_markers(places, defs, st, w, false);
	};
	// Nothing heard: only the quests with no 'heard' line are known (ledger, spare).
	auto v = eval();
	CHECK(v.size() == 2 && shown(v, "ledger") == 1 && shown(v, "spare") == 1);
	CHECK(shown(v, "tale") == 0 && shown(v, "oar") == 0 && shown(v, "hidden") == 0);
	CHECK(shown(v, "ghost") == 0);    // Not in quests.txt: never shown.
	w.flags[1990] = 1;                // Tale becomes known: its 'known' row only.
	v             = eval();
	CHECK(shown(v, "tale") == 1 && shows_stage(v, "tale", Place_stage::known));
	// Started: known, started and step:1 (the first step line).
	w.flags[1991] = 1;
	v             = eval();
	CHECK(shown(v, "tale") == 3);
	CHECK(shows_stage(v, "tale", Place_stage::started) && shows_stage(v, "tale", Place_stage::step, 1));
	CHECK(!shows_stage(v, "tale", Place_stage::step, 2));
	w.flags[1994] = 1;    // Step 2 becomes current: step:1 goes, step:2 comes.
	v             = eval();
	CHECK(shown(v, "tale") == 3 && shows_stage(v, "tale", Place_stage::step, 2));
	CHECK(!shows_stage(v, "tale", Place_stage::step, 1));
	w.flags[1980] = 1;    // HIDE_WHEN true hides that row.
	v             = eval();
	CHECK(shown(v, "ledger") == 0 && shown(v, "spare") == 1);
	w.flags[1980] = 0;
	w.flags[1992] = 1;    // Completed hides every row.
	v             = eval();
	CHECK(shown(v, "tale") == 0);
	w.flags[1997] = 1;    // Ledger completed, spare failed.
	v             = eval();
	CHECK(shown(v, "ledger") == 0 && shown(v, "spare") == 0 && v.empty());
	w.flags[1998] = 1;    // Oar known.
	v             = eval();
	CHECK(shown(v, "oar") == 1);
	// The cheat shows every row, even for unknown quests and ones that are done.
	v = visible_markers(places, defs, st, w, true);
	CHECK(v.size() == 10 && shown(v, "hidden") == 1 && shown(v, "ghost") == 1 && shown(v, "tale") == 5);
	World_places none;
	CHECK(visible_markers(none, defs, st, w, true).empty());
}

static void test_regions() {
	World_places             p;
	std::vector<std::string> errs;
	p.parse_text(slurp(src_dir() + "/mui/quest_places.txt"), "quest_places.txt", errs);
	const Region_row* r = p.region_at(0, 2200, 1900);
	CHECK(r && r->name == "Moonshade" && r->cx == 2297 && r->cy == 1924);
	CHECK(p.region_at(0, 2100, 1723) == r);    // Corner tiles are inside.
	CHECK(p.region_at(0, 2494, 2126) == r);
	CHECK(p.region_at(0, 2495, 1900) == nullptr && p.region_at(0, 2200, 2127) == nullptr);
	CHECK(p.region_at(1, 2200, 1900) == nullptr);    // Regions are map 0.
	r = p.region_at(0, 1022, 1770);
	CHECK(r && r->name == "Fawn");
	CHECK(p.find_region("Fawn") == r && p.find_region("Nowhere") == nullptr);
	// Kinds: absent or unknown means place; known words, in any case, give their kind.
	CHECK(p.find_region("Moonshade")->kind == Place_kind::place);
	CHECK(p.find_region("Fawn")->kind == Place_kind::town);
	CHECK(p.find_region("Skullcrusher Mine")->kind == Place_kind::dungeon);
	CHECK(p.find_region("Temple Rock")->kind == Place_kind::shrine);
	CHECK(p.find_region("Hidden Spring")->kind == Place_kind::poi);
	CHECK(p.find_region("Odd Place")->kind == Place_kind::place);
	World_places q;    // Reversed corners are put in order.
	q.parse_text("region Back | 20 | 40 | 10 | 30 | 15 | 35 | x\n", "t", errs);
	CHECK(q.region_at(0, 15, 35) != nullptr);
}

static void test_real_lines() {
	// Rows copied from mod/serpent_restored/src/quest_places.txt (content/quest-data 4256302).
	std::string t;
	t += "# --- Places ---\n";
	t += "batlin_trail | known | region | 904 | 2616 | 0 | 0 | region | Monitor, where Batlin's trail is first"
		 " marked | centre of Monitor (location_ids.uc)\n";
	t += "batlin_trail | step:2 | step | 1890 | 999 | 0 | 0 | exact | Shamino's castle keep, where Batlin fled"
		 " | hound.uc:710 (Hound lead)\n";
	t += "aram_dols_lich | known | target | 3047 | 2523 | 2 | 0 | exact | Aram-Dol's lair, where the blue orb lies"
		 " | silverseed.uc header: blue orb 450:10; U7IREG\n";
	t += "region Monitor | 672 | 2432 | 1136 | 2800 | 904 | 2616 | vendor/sifixes/misc/location_ids.uc"
		 " getLocationID\n";
	t += "unplaced mosh_songs | Mosh by day | she moves between six shop posts on the clock; the home is used\n";
	World_places             p;
	std::vector<std::string> errs;
	CHECK(p.parse_text(t, "real", errs) == 5);
	CHECK(errs.empty());
	CHECK(p.rows().size() == 3 && p.regions().size() == 1 && p.unplaced().size() == 1);
	CHECK(p.rows()[0].label == "Monitor, where Batlin's trail is first marked");
	CHECK(p.rows()[2].z == 2 && p.rows()[2].fix == "exact");
	CHECK(p.region_at(0, 904, 2616) && p.region_at(0, 904, 2616)->name == "Monitor");
}

// ---------------------------------------------------------------- geo
static void test_geo() {
	std::vector<std::string> errs;
	World_geo                g;
	CHECK(!g.parse_text("", "empty", errs) && !g.valid());
	CHECK(g.is_overworld(100, 100));    // No file: everything counts.
	const std::string text = slurp(src_dir() + "/../data/si/worldmap_si.txt");
	errs.clear();
	CHECK(g.parse_text(text, "worldmap_si.txt", errs));
	CHECK(errs.empty());
	CHECK(g.valid() && g.points().size() >= 12 && g.blocks().size() >= 10 && g.entrances().size() == 49);
	// The fit: the 12 landmarks (Skullcrusher, Spinebreaker, Glacier, Furnace, Claw included) lie within 6 picture pixels
	// (the worst are the wide regions Furnace and Claw), 3.2 on average.
	CHECK(g.max_error() < 6.0f);
	CHECK(g.rms_error() < 3.2f);
	// Overworld: Fawn, Monitor, Moonshade, the Ice Plains; not Sunrise Isle, the Silver Seed, Monk Isle's inside.
	CHECK(g.is_overworld(1040, 1790) && g.is_overworld(930, 2610) && g.is_overworld(2322, 1914) && g.is_overworld(1236, 466));
	CHECK(!g.is_overworld(1500, 100) && !g.is_overworld(2700, 2900) && !g.is_overworld(2604, 967));
	CHECK(!g.is_overworld(-1, 5) && !g.is_overworld(3072, 5));
	// Every entrance leaves the overworld and leads into a block.
	int surface = 0;
	for (const Geo_entrance& e : g.entrances()) {
		surface += g.is_overworld(e.sx, e.sy) ? 1 : 0;
		CHECK(!g.is_overworld(e.dx, e.dy));
	}
	CHECK(surface >= 45);
	int sx = 0, sy = 0;
	CHECK(g.nearest_entrance(2604, 967, sx, sy) && sx == 2283 && sy == 828);
	// The picture scale: a 4x picture gives 4x the pixel and the same tile back.
	float px = 0, py = 0, qx = 0, qy = 0;
	g.to_picture(1040, 1790, 201, 200, px, py);
	g.to_picture(1040, 1790, 804, 800, qx, qy);
	CHECK(std::fabs(qx - 4 * px) < 0.01f && std::fabs(qy - 4 * py) < 0.01f);
	int tx = 0, ty = 0;
	g.to_tile(qx, qy, 804, 800, tx, ty);
	CHECK(std::abs(tx - 1040) <= 17 && std::abs(ty - 1790) <= 17);
	CHECK(!g.in_world_pixel(3, 100, 201, 200) && g.in_world_pixel(100, 100, 201, 200) && g.in_world_pixel(400, 400, 804, 800));
	// A bad line is reported and skipped; one point is not a calibration.
	errs.clear();
	World_geo b;
	CHECK(!b.parse_text("point A 1 1 5 5\nbogus 1\nblock X 3 3 1 1\n", "bad.txt", errs));
	CHECK(errs.size() == 3 && errs[0].find("bad.txt:2:") == 0);
	// A mod's own file with its own picture size.
	World_geo m;
	errs.clear();
	CHECK(m.parse_text("picture 1000 1000\npoint A 0 0 0 0\npoint B 3000 3000 900 900\n", "m.txt", errs));
	m.to_picture(1500, 1500, 1000, 1000, px, py);
	CHECK(std::fabs(px - 450) < 1 && std::fabs(py - 450) < 1);
	// The fog pass: frame and margin blocks stay in view with nothing explored; an overworld pixel is fogged.
	{
		const int            w = 201, h = 200;
		std::vector<uint8_t> pic(size_t(w) * h, 7);
		World_store          none;
		std::vector<uint8_t> out;
		compose_fog_soft(pic.data(), w, h, g, none, 0, Art_style::classic, test_palette(), 99, 1, 1, out);
		CHECK(out[size_t(3) * w + 3] == 7);        // Frame.
		CHECK(out[size_t(20) * w + 80] == 7);      // The banner (decor).
		CHECK(out[size_t(34) * w + 120] == 99);    // Sea over the Sunrise Isle block, nothing explored.
		CHECK(out[size_t(120) * w + 85] == 99);    // Fawn, unexplored.
		World_store seen;
		seen.reveal_disc(0, 1040 / 16, 1790 / 16, 3);
		compose_fog_soft(pic.data(), w, h, g, seen, 0, Art_style::classic, test_palette(), 99, 1, 1, out);
		CHECK(out[size_t(120) * w + 85] == 7);
	}
	// The surface tile is saved only while set.
	World_store st;
	CHECK(st.to_text().find("surface") == std::string::npos);
	st.set_surface(5, 6);
	World_store back;
	back.read_text(st.to_text());
	int sx2 = 0, sy2 = 0;
	CHECK(st.to_text().find("surface 5 6") != std::string::npos && back.surface(sx2, sy2) && sx2 == 5 && sy2 == 6);
	// Chunks the filter refuses are never recorded.
	World_store only;
	only.set_filter([](int, int cx, int) {
		return cx < 10;
	});
	only.reveal_rect_tiles(0, 0, 0, 16 * 20, 16);
	CHECK(only.revealed(0, 9, 0) && !only.revealed(0, 10, 0) && only.revealed_count(0) == 20);
}

// ---------------------------------------------------------------- automatic points of interest
static Scan_object obj(int shape, int frame, int tx, int ty) {
	Scan_object o;
	o.shape = shape;
	o.frame = frame;
	o.tx    = tx;
	o.ty    = ty;
	return o;
}

static Scan_object egg_to(int tx, int ty, int dx, int dy) {
	Scan_object o;
	o.shape    = 275;
	o.tx       = tx;
	o.ty       = ty;
	o.teleport = true;
	o.dest_x   = dx;
	o.dest_y   = dy;
	return o;
}

static int count_kind(const std::vector<Poi>& v, Place_kind k) {
	return int(std::count_if(v.begin(), v.end(), [k](const Poi& p) {
		return p.kind == k;
	}));
}

static void test_poi_rules() {
	std::vector<std::string> errs;
	Poi_rules                r;
	CHECK(r.parse_text(
				  "merge 8\n"
				  "group gate 16 1 * 10 | Serpent Gate | 160\n"
				  "group town 16 6 * 24 | Town | 156 161\n"
				  "group town 16 3 5 24 | Settlement | 156 161\n"
				  "shape 617 * shrine 16 | Well\n"
				  "entrance dungeon 16 | Way down\n"
				  "apart dungeon gate 20\n"
				  "name town 1000 1000 50 | Testville\n"
				  "group nonsense 1 1 * 1 | X | 1\n"
				  "shape 5 * gate 16\n"
				  "group town 16 6 2 24 | Bad | 156\n"
				  "bogus\n",
				  "rules", errs)
		  == 8);
	CHECK(errs.size() == 4);
	CHECK(r.groups().size() == 3 && r.shapes().size() == 1 && r.entrances().size() == 1 && r.names().size() == 1);
	CHECK(r.wants(160) && r.wants(617) && r.wants(161) && !r.wants(162));
	CHECK(!r.stamp().empty());
	Poi_rules same;
	same.parse_text("merge 8\n", "x", errs);
	CHECK(same.stamp() != r.stamp());

	World_geo         g;
	const std::string text = slurp(src_dir() + "/../data/si/worldmap_si.txt");
	g.parse_text(text, "worldmap_si.txt", errs);
	std::vector<Scan_object> objs;
	// Two gates of four pieces each, one of them in a margin block (the gates' hub, not overworld).
	for (int i = 0; i < 4; i++) {
		objs.push_back(obj(160, i, 1081 + (i % 2) * 4, 1562 + (i / 2) * 4));
		objs.push_back(obj(160, i, 2807 + (i % 2) * 4, 503 + (i / 2) * 4));
	}
	// A town of 8 roof pieces round (1000, 1000), a settlement of 4 at (1500, 1500), a lone roof of 2.
	for (int i = 0; i < 8; i++) {
		objs.push_back(obj(156, 0, 990 + (i % 4) * 6, 995 + (i / 4) * 6));
	}
	for (int i = 0; i < 4; i++) {
		objs.push_back(obj(161, 0, 1500 + i * 5, 1500));
	}
	objs.push_back(obj(156, 0, 2000, 2000));
	objs.push_back(obj(156, 0, 2004, 2000));
	objs.push_back(obj(617, 0, 2279, 313));
	objs.push_back(obj(999, 0, 2300, 300));    // Not in the rules.
	// Ways below: one into a margin block, one beside the Fawn gate (its own egg), one overworld to overworld.
	objs.push_back(egg_to(1223, 620, 88, 1849));
	objs.push_back(egg_to(1080, 1575, 2807, 503));
	objs.push_back(egg_to(1402, 472, 1530, 498));
	const std::vector<Poi> found = r.find(objs, g);
	CHECK(count_kind(found, Place_kind::gate) == 1);
	CHECK(count_kind(found, Place_kind::town) == 2);
	CHECK(count_kind(found, Place_kind::shrine) == 1);
	CHECK(count_kind(found, Place_kind::dungeon) == 1);
	CHECK(found.size() == 5);
	for (const Poi& p : found) {
		if (p.kind == Place_kind::gate) {
			CHECK(p.tx == 1083 && p.ty == 1564 && p.count == 4 && p.radius == 16 + 2 && p.name == "Serpent Gate");
		}
		if (p.kind == Place_kind::town && p.count == 8) {
			CHECK(p.name == "Testville");
		}
		if (p.kind == Place_kind::town && p.count == 4) {
			CHECK(p.name == "Settlement");
		}
		if (p.kind == Place_kind::dungeon) {
			CHECK(p.tx == 1223 && p.ty == 620 && p.name == "Way down");
		}
	}
	// Deterministic: the same objects in another order give the same list.
	std::vector<Scan_object> rev(objs.rbegin(), objs.rend());
	const std::vector<Poi>   again = r.find(rev, g);
	CHECK(poi_cache_text("s", again) == poi_cache_text("s", found));
	// Keys are stable and differ per POI.
	CHECK(found[0].key() == found[0].key() && found[0].key() != found[1].key());
	CHECK(found[0].key().rfind("poi:", 0) == 0);

	// Cache: round trip; another stamp or a bad line is refused and leaves the list alone.
	std::vector<Poi> back;
	CHECK(poi_cache_read(poi_cache_text("abc", found), "abc", back));
	CHECK(poi_cache_text("abc", back) == poi_cache_text("abc", found));
	std::vector<Poi> keep = back;
	CHECK(!poi_cache_read(poi_cache_text("abc", found), "abd", keep) && keep.size() == back.size());
	CHECK(!poi_cache_read("worldmap_pois 1 abc 2\npoi gate 1 2 3 4 G\n", "abc", keep));
	CHECK(!poi_cache_read("worldmap_pois 1 abc 1\npoi castle 1 2 3 4 G\n", "abc", keep));
	CHECK(poi_cache_read("worldmap_pois 1 abc 0\n", "abc", keep) && keep.empty());

	// The mod's say: a region of the same kind (or any region over a town) stands for the POI; poi rows hide and rename.
	World_places pl;
	errs.clear();
	CHECK(pl.parse_text(
				  "region Testville Proper | 980 | 980 | 1020 | 1020 | 1000 | 1000 | mod\n"
				  "region Gate Garden | 1070 | 1550 | 1100 | 1580 | 1085 | 1565 | mod | gate\n"
				  "poi hide | 1223 | 620 | 4\n"
				  "poi name | 2279 | 313 | 10 | Well of Enthusiasm\n"
				  "poi name | 1505 | 1500 | 20 | Old Camp | poi\n"
				  "poi name | 1 | 1 | 5\n"
				  "poi move | 1 | 1 | 5\n",
				  "mod", errs)
		  == 5);
	CHECK(errs.size() == 2 && pl.poi_edits().size() == 3);
	const std::vector<Poi> merged = merge_with_places(found, pl);
	CHECK(merged.size() == 2);
	bool well = false;
	bool camp = false;
	for (const Poi& p : merged) {
		well = well || (p.name == "Well of Enthusiasm" && p.kind == Place_kind::shrine);
		camp = camp || (p.name == "Old Camp" && p.kind == Place_kind::poi);
	}
	CHECK(well && camp);
	// A region without a kind over a gate leaves the gate.
	World_places plain;
	plain.parse_text("region Fawn | 858 | 1533 | 1187 | 2007 | 1022 | 1770 | mod\n", "mod", errs);
	CHECK(count_kind(merge_with_places(found, plain), Place_kind::gate) == 1);
	// No rules, no POIs; without a geography every tile counts and no egg is an entrance.
	CHECK(Poi_rules().find(objs, g).empty());
	CHECK(count_kind(r.find(objs, nogeo), Place_kind::gate) == 2 && count_kind(r.find(objs, nogeo), Place_kind::dungeon) == 0);
}

static void test_poi_data() {
	// The bundled rules parse cleanly.
	std::vector<std::string> errs;
	Poi_rules                r;
	CHECK(r.parse_text(slurp(src_dir() + "/../data/si/worldmap_poi_si.txt"), "worldmap_poi_si.txt", errs) > 10);
	CHECK(errs.empty());
	for (const auto& e : errs) {
		std::cerr << e << '\n';
	}
	CHECK(r.wants(160) && r.entrances().size() == 1);
}

int main(int argc, char** argv) {
	if (argc == 3 && std::string(argv[1]) == "--file") {
		return file_report(argv[2]);
	}
	test_disc();
	test_rect();
	test_places_pins();
	test_roundtrip();
	test_track();
	test_fog();
	test_art();
	test_places();
	test_regions();
	test_real_lines();
	test_geo();
	test_poi_rules();
	test_poi_data();
	std::cout << "worldmap_test: " << passed << " passed, " << failed << " failed\n";
	return failed ? 1 : 0;
}
