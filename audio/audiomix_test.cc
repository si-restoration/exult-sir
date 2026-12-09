/*
 *  Copyright (C) 2026  The Exult Team
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation; either version 2 of the License, or
 *  (at your option) any later version.
 *
 *  This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with this program; if not, write to the Free Software
 *  Foundation, Inc., 59 Temple Place - Suite 330, Boston, MA  02111-1307, USA.
 */
// Unit tests of audiomix_core: the music state file, the fade controller, stings and the positional model.
#include "audiomix_core.h"

#include <cstdlib>
#include <iostream>
using namespace Audiomix;
static int failures = 0;
#define CHECK(cond)                                                           \
	do {                                                                      \
		if (!(cond)) {                                                        \
			failures++;                                                       \
			std::cerr << "FAIL line " << __LINE__ << ": " #cond << std::endl; \
		}                                                                     \
	} while (0)
static const char* const sample_states = R"(version 1
fade out=1000 in=1500
state explore 1-10,40
state combat 11,12,13   # fights
state town 20-22
transition combat->explore out=500 in=2000
transition town->explore out=0 in=0
sting quest=gwenno status=completed -> 900 volume=80
sting quest=* status=started -> 901
sting place=Fawn -> 902 category=interface
sting place=* -> 903
)";

static void test_parse_states() {
	Music_rules              r;
	std::vector<std::string> errors;
	CHECK(parse_music_states(sample_states, r, &errors) == 10);
	CHECK(errors.empty());
	CHECK(r.defaults.out_ms == 1000 && r.defaults.in_ms == 1500);
	CHECK(r.states.size() == 3);
	CHECK(state_of(r, 7) == "explore" && state_of(r, 40) == "explore" && state_of(r, 12) == "combat");
	CHECK(state_of(r, 21) == "town" && state_of(r, 30).empty() && state_of(r, -1).empty());
	CHECK(r.stings.size() == 4);
	CHECK(r.stings[0].sfx == 900 && r.stings[0].volume == 80 && r.stings[0].status == "completed");
	CHECK(r.stings[2].category == 1);
	// Bad lines are skipped with a message and do not stop the file.
	CHECK(parse_music_states("state combat\nbogus 1\nfade out=x\nstate a 3-1\nsting quest=a -> -1\nstate ok 5\n", r, &errors) == 1);
	CHECK(errors.size() == 5);
	CHECK(errors[0].rfind("music_states.txt:1:", 0) == 0);
	// Empty and comment-only files are empty rules.
	CHECK(parse_music_states("", r) == 0 && r.empty());
	CHECK(parse_music_states("# nothing\n\n", r) == 0 && r.empty());
	// Fade lengths are held between 100 ms and 5 s; 0 stays 0.
	CHECK(parse_music_states("fade out=5 in=99999\n", r) == 1 && r.defaults.out_ms == min_fade_ms
		  && r.defaults.in_ms == max_fade_ms);
	CHECK(parse_music_states("fade out=0 in=0\n", r) == 1 && r.defaults.out_ms == 0 && r.defaults.in_ms == 0);
}

static void test_plan() {
	Music_rules r;
	parse_music_states(sample_states, r);
	// explore (3) to combat (12): the default times.
	Fade_plan p = plan_transition(r, 3, 12);
	CHECK(p.fade && p.times.out_ms == 1000 && p.times.in_ms == 1500);
	// combat to explore: the transition row.
	p = plan_transition(r, 12, 3);
	CHECK(p.fade && p.times.out_ms == 500 && p.times.in_ms == 2000);
	// town to explore: switched off for that pair.
	p = plan_transition(r, 21, 3);
	CHECK(!p.fade);
	// explore to town has no row: the defaults.
	CHECK(plan_transition(r, 3, 21).fade);
	// Same state, same track, unknown tracks: the stock cut.
	CHECK(!plan_transition(r, 3, 4).fade);
	CHECK(!plan_transition(r, 12, 12).fade);
	CHECK(!plan_transition(r, 50, 51).fade);
	CHECK(!plan_transition(r, -1, 3).fade);
	// One listed and one unlisted track are different states.
	CHECK(plan_transition(r, 3, 50).fade);
	// No data: never a fade.
	Music_rules none;
	CHECK(!plan_transition(none, 3, 12).fade);
}

static void test_stings() {
	Music_rules r;
	parse_music_states(sample_states, r);
	const Sting* s = find_sting(r, Sting_kind::quest, "gwenno", "completed");
	CHECK(s && s->sfx == 900);
	s = find_sting(r, Sting_kind::quest, "gwenno", "started");
	CHECK(s && s->sfx == 901);    // The first row wants completed; the wildcard row takes started.
	CHECK(!find_sting(r, Sting_kind::quest, "gwenno", "failed"));
	s = find_sting(r, Sting_kind::place, "Fawn", "");
	CHECK(s && s->sfx == 902);
	s = find_sting(r, Sting_kind::place, "Moonshade", "");
	CHECK(s && s->sfx == 903);
	Music_rules none;
	CHECK(!find_sting(none, Sting_kind::place, "Fawn", ""));
}

// A fade runs in the stated time and falls and rises in a straight line.
static void test_fader() {
	Music_fader f;
	CHECK(!f.active() && f.gain() == 1000);
	f.begin(10000, Fade_times{1000, 1500});
	CHECK(f.active() && f.phase() == Music_fader::Phase::out);
	int  switch_at    = -1;
	int  done_at      = -1;
	int  last         = 1000;
	bool monotone_out = true;
	bool monotone_in  = true;
	int  g250         = -1;
	int  g500         = -1;
	int  g1750        = -1;
	for (int t = 0; t <= 3000; t += 25) {
		const auto st = f.tick(10000 + static_cast<uint32_t>(t));
		if (st.switch_now) {
			switch_at = t;
			CHECK(st.gain == 0);
		}
		if (switch_at < 0) {
			monotone_out = monotone_out && st.gain <= last;
		} else if (t > switch_at) {
			monotone_in = monotone_in && st.gain >= last;
		}
		if (t == 250) {
			g250 = st.gain;
		}
		if (t == 500) {
			g500 = st.gain;
		}
		if (t == 1750) {
			g1750 = st.gain;
		}
		last = st.gain;
		if (st.done) {
			done_at = t;
			break;
		}
	}
	CHECK(switch_at == 1000);
	CHECK(done_at == 2500);    // 1000 out, then 1500 in.
	CHECK(monotone_out && monotone_in);
	CHECK(g250 == 750 && g500 == 500);    // Straight line down.
	CHECK(g1750 == 500);                  // 750 ms into a 1500 ms fade in.
	CHECK(!f.active() && f.gain() == 1000);
	// Idle: ticks change nothing.
	CHECK(f.tick(99999).gain == 1000);
	// A fade with no out time switches at the first tick.
	f.begin(0, Fade_times{0, 1000});
	auto st = f.tick(0);
	CHECK(st.switch_now && st.gain == 0);
	// Cancel puts the gain back.
	f.cancel();
	f.begin(0, Fade_times{1000, 1000});
	f.tick(500);
	CHECK(f.gain() == 500);
	f.cancel();
	CHECK(!f.active() && f.gain() == 1000);
	// A fade begun in the middle of a fade in turns round from where it is.
	f.begin(0, Fade_times{1000, 1000});
	f.tick(1000);
	f.tick(1500);
	CHECK(f.gain() == 500);
	f.begin(1500, Fade_times{1000, 1000});
	CHECK(f.tick(2000).gain == 250);
}

static Positional_rules defaults() {
	Positional_rules r;
	CHECK(parse_positional("version 1\n", r) == 0);
	return r;
}

static void test_positional() {
	const Positional_rules r = defaults();
	// On flat ground the defaults give exactly what stock gives.
	bool same = true;
	for (int dx = -26; dx <= 26; dx++) {
		for (int dy = -26; dy <= 26; dy++) {
			const Placement a = place_sound(r, dx, dy, 0);
			const Placement b = stock_placement(dx, dy, 0, 0);
			if (b.distance > 256) {
				same = same && a.distance > 256;
			} else {
				same = same && a.distance == b.distance;
				// Stock's pan is not limited to +-256 (the mixer treats more as one-sided), ours is.
				same = same && a.balance == std::max(-256, std::min(256, b.balance));
			}
		}
	}
	CHECK(same);
	// Left and right.
	CHECK(place_sound(r, -10, 0, 0).balance < 0);
	CHECK(place_sound(r, 10, 0, 0).balance > 0);
	CHECK(place_sound(r, 10, 0, 0).balance == -place_sound(r, -10, 0, 0).balance);
	CHECK(place_sound(r, 0, 0, 0).balance == 0 && place_sound(r, 0, 12, 0).balance == 0);
	CHECK(place_sound(r, 20, 0, 0).balance == 256 && place_sound(r, 22, 0, 0).balance == 256);
	// The level falls with distance and is out of hearing past the range.
	int last = -1;
	for (int d = 0; d <= 24; d++) {
		const int dist = place_sound(r, d, 0, 0).distance;
		CHECK(dist >= last);
		last = dist;
	}
	CHECK(place_sound(r, 0, 0, 0).distance == 0 && place_sound(r, 24, 0, 0).distance == 256);
	CHECK(place_sound(r, 25, 0, 0).distance > 256);
	CHECK(place_sound(r, 20, 20, 0).distance > 256);    // The corner is further than the edge.
	// Height costs distance either way.
	CHECK(place_sound(r, 5, 0, 2).distance == place_sound(r, 5, 0, 0).distance + 16);
	CHECK(place_sound(r, 5, 0, -2).distance == place_sound(r, 5, 0, 2).distance);
	// Data changes the model.
	Positional_rules t;
	CHECK(parse_positional("range 10\npan_width 10\npan 50\ncurve linear\nlift_falloff 0\ncentre sfx 12,40-45\n", t) == 6);
	CHECK(place_sound(t, 5, 0, 0).distance == 128);    // Linear: half the range, half the distance.
	CHECK(place_sound(t, 5, 0, 3).distance == 128);
	CHECK(place_sound(t, 5, 0, 0).balance == 64);    // Half way to the side, at half strength.
	CHECK(place_sound(t, 10, 0, 0).balance == 128);
	CHECK(place_sound(t, 11, 0, 0).distance > 256);
	CHECK(is_centred(t, 12) && is_centred(t, 43) && !is_centred(t, 13) && !is_centred(t, 46));
	// Quadratic: half the range is a quarter of the distance.
	CHECK(place_sound(r, 12, 0, 0).distance == 64);
	// Bad lines are reported and skipped.
	std::vector<std::string> errors;
	CHECK(parse_positional("range 0\nrange 30\ncurve cubic\npan 200\nbogus\n", t, &errors) == 1);
	CHECK(errors.size() == 4 && t.range_tiles == 30 && t.loaded);
}

int main() {
	test_parse_states();
	test_plan();
	test_stings();
	test_fader();
	test_positional();
	if (failures) {
		std::cerr << failures << " check(s) failed" << std::endl;
		return 1;
	}
	std::cout << "audiomix_test: all checks passed" << std::endl;
	return 0;
}
