/*
 *  moons_test.cc - Unit tests for the moon phases and positions.
 *
 *  Copyright (C) 2025  The Exult Team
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
 *  Foundation, Inc., 59 Temple Place - Suite 330, Boston, MA 02111-1307, USA.
 */
#ifdef HAVE_CONFIG_H
#	include <config.h>
#endif
#include "moons_core.h"

#include <cmath>
#include <fstream>
#include <iostream>
#include <sstream>
using namespace Moons;
static int failures = 0;
#define CHECK(cond)                                                                       \
	do {                                                                                  \
		if (!(cond)) {                                                                    \
			std::cerr << __FILE__ << ':' << __LINE__ << ": CHECK failed: " #cond << '\n'; \
			++failures;                                                                   \
		}                                                                                 \
	} while (0)

static bool near(float a, float b, float eps = 0.001f) {
	return std::fabs(a - b) <= eps;
}

static const char* bundled
		= "moon Trammel 9 0 8 100 190 205 255 0\nmoon Felucca 14 0 8 80 255 225 170 25\nfull_transit 1\narc 12\n";

static Data parse(const std::string& text, std::string* error = nullptr) {
	Data d;
	Parse(text, d, error);
	return d;
}

static void test_parse() {
	std::string error;
	Data        d;
	CHECK(Parse(bundled, d, &error));
	CHECK(d.moons.size() == 2);
	CHECK(d.moons[0].name == "Trammel" && d.moons[1].name == "Felucca");
	CHECK(d.moons[0].cycle_days == 9.0f && d.moons[1].cycle_days == 14.0f);
	CHECK(d.moons[1].tilt_deg == 25.0f && d.moons[1].r == 255 && d.moons[1].b == 170);
	CHECK(d.full_transit_hour == 1.0f && d.arc_hours == 12.0f);
	CHECK(!d.empty());
	CHECK(parse("").empty());
	CHECK(parse("# nothing\n\n").empty());
	// The bundled file itself, when the test runs from the source tree.
	for (const char* path : {"data/bg/moons.txt", "../data/bg/moons.txt"}) {
		std::ifstream in(path);
		if (in) {
			std::stringstream text;
			text << in.rdbuf();
			const Data file = parse(text.str(), &error);
			CHECK(file.moons.size() == 2);
			break;
		}
	}
}

// A bad line ignores the whole file, with one line saying which.
static void test_fail_safe() {
	const char* bad[] = {
			"moon A 9 0 8 100 1 2 3 0\nmoon B x 0 8 100 1 2 3 0\n",    // Not a number.
			"moon A 9 0 8 100 1 2 3\n",                                // Too few.
			"moon A 9 0 8 100 1 2 3 0 9\n",                            // Too many.
			"moon A 0 0 8 100 1 2 3 0\n",                              // Cycle 0.
			"moon A 9 0 1 100 1 2 3 0\n",                              // One phase.
			"moon A 9 0 8.5 100 1 2 3 0\n",                            // Part of a phase.
			"moon A 9 0 8 100 300 2 3 0\n",                            // Colour out of range.
			"moon A 9 0 8 100 1 2 3 0\narc 0\n",                       // Arc.
			"moon A 9 0 8 100 1 2 3 0\nfull_transit 24\n",             // Transit.
			"moon A 9 0 8 100 1 2 3 0\nmoonlight 3\n",                 // Unknown row.
			"moon\n",                                                  // No name.
	};
	for (const char* text : bad) {
		std::string error;
		Data        d;
		CHECK(!Parse(text, d, &error));
		CHECK(d.empty());
		CHECK(error.rfind("MOONS: ignored, line ", 0) == 0);
	}
	std::string error;
	parse("moon A 9 0 8 100 1 2 3 0\nbogus\n", &error);
	CHECK(error == "MOONS: ignored, line 2: unknown row 'bogus'");
}

// Phases over the 126 days after which both moons repeat, against hand-worked values.
static void test_phases() {
	const Data d           = parse(bundled);
	const int  trammel[9]  = {0, 0, 1, 2, 3, 4, 5, 6, 7};
	const int  felucca[14] = {0, 0, 1, 1, 2, 2, 3, 4, 4, 5, 5, 6, 6, 7};
	for (int day = 0; day < 126; day++) {
		CHECK(Phase(d.moons[0], day) == trammel[day % 9]);
		CHECK(Phase(d.moons[1], day) == felucca[day % 14]);
		CHECK(Phase(d.moons[0], day + 126) == Phase(d.moons[0], day));
		CHECK(Phase(d.moons[1], day + 126) == Phase(d.moons[1], day));
	}
	// An offset moves the cycle.
	Moon_def shifted    = d.moons[0];
	shifted.offset_days = 4.0f;
	CHECK(Phase(shifted, 0) == 3);
	CHECK(Phase(shifted, 5) == 0);
	// The phase changes exactly at midnight: 23:59 of day 1 is day 1's, 00:00 of day 2 is day 2's.
	CHECK(State(d, d.moons[0], 1, 23, 59).phase == 0);
	CHECK(State(d, d.moons[0], 2, 0, 0).phase == 1);
	CHECK(State(d, d.moons[0], 2, 0, 0).phase == State(d, d.moons[0], 2, 23, 59).phase);
}

static void test_positions() {
	const Data      d = parse(bundled);
	const Moon_def& t = d.moons[0];
	// Full Trammel (day 5, phase 4): highest at 01:00, up from 19:00 to 07:00, all night.
	const Moon_state full = State(d, t, 5, 1, 0);
	CHECK(full.phase == 4 && near(full.illum, 1.0f));
	CHECK(near(full.transit_hour, 1.0f) && near(full.up, 1.0f));
	CHECK(near(full.elevation, 0.88f));
	for (const int hour : {20, 21, 22, 23, 0, 2, 3, 4, 5, 6}) {
		CHECK(State(d, t, 5, hour, 0).up > 0.0f);
	}
	CHECK(State(d, t, 5, 12, 0).up == 0.0f);
	CHECK(State(d, t, 5, 12, 0).dir_x == 0.0f);
	CHECK(State(d, t, 5, 19, 30).up > 0.0f && State(d, t, 5, 19, 30).up < 0.2f);
	// Rises in the east, as the sun does, and sets in the west.
	CHECK(State(d, t, 5, 19, 30).dir_x > 0.9f);
	CHECK(State(d, t, 5, 6, 30).dir_x < -0.9f);
	// New moon (day 0): highest at 13:00, so it is not up at night.
	const Moon_state fresh = State(d, t, 0, 13, 0);
	CHECK(near(fresh.illum, 0.0f) && near(fresh.transit_hour, 13.0f) && near(fresh.up, 1.0f));
	CHECK(State(d, t, 0, 22, 0).up == 0.0f && State(d, t, 0, 2, 0).up == 0.0f);
	// First quarter (day 3, phase 2): highest at 19:00, up in the evening, down before dawn.
	const Moon_state fq = State(d, t, 3, 19, 0);
	CHECK(fq.phase == 2 && near(fq.illum, 0.5f) && near(fq.transit_hour, 19.0f) && near(fq.up, 1.0f));
	CHECK(State(d, t, 3, 21, 0).up > 0.0f && State(d, t, 3, 5, 0).up == 0.0f);
	// Last quarter (day 7, phase 6): highest at 07:00, up before dawn, down in the evening.
	const Moon_state lq = State(d, t, 7, 7, 0);
	CHECK(lq.phase == 6 && near(lq.illum, 0.5f) && near(lq.transit_hour, 7.0f) && near(lq.up, 1.0f));
	CHECK(State(d, t, 7, 4, 0).up > 0.0f && State(d, t, 7, 21, 0).up == 0.0f);
	// Crescents sit near dusk (waxing, phase 1, highest 16:00) and dawn (waning, phase 7, highest 10:00).
	CHECK(near(State(d, t, 2, 0, 0).transit_hour, 16.0f) && State(d, t, 2, 19, 0).up > 0.0f && State(d, t, 2, 23, 30).up == 0.0f);
	CHECK(near(State(d, t, 8, 0, 0).transit_hour, 10.0f) && State(d, t, 8, 5, 0).up > 0.0f && State(d, t, 8, 21, 0).up == 0.0f);
	// Felucca's tilt turns its arc: at its highest it is not due south as Trammel's is.
	const Moon_state f = State(d, d.moons[1], 7, 1, 0);
	CHECK(f.phase == 4 && near(f.up, 1.0f));
	CHECK(near(std::hypot(f.dir_x, f.dir_y), 1.0f));
	CHECK(std::fabs(State(d, t, 5, 1, 0).dir_x) < 0.01f && std::fabs(f.dir_x) > 0.3f);
}

// A double new moon night: day 0 and day 1 both have Trammel and Felucca at phase 0, so both are dark; day 5 is full.
static void test_double_new() {
	const Data d = parse(bundled);
	for (const int day : {0, 1}) {
		const std::vector<Moon_state> s = States(d, day, 1, 0);
		CHECK(s.size() == 2);
		CHECK(s[0].phase == 0 && s[1].phase == 0);
		CHECK(s[0].illum == 0.0f && s[1].illum == 0.0f);
	}
	const std::vector<Moon_state> bright = States(d, 5, 1, 0);
	CHECK(bright[0].illum > 0.99f);
}

static void test_empty() {
	const Data d;
	CHECK(d.empty());
	CHECK(States(d, 5, 1, 0).empty());
	const Data bad = parse("moon A 9 0 8 100 1 2 3 0\nbogus\n");
	CHECK(States(bad, 5, 1, 0).empty());
}

int main() {
	test_parse();
	test_fail_safe();
	test_phases();
	test_positions();
	test_double_new();
	test_empty();
	if (failures) {
		std::cerr << failures << " check(s) failed\n";
		return 1;
	}
	std::cout << "moons_test: all passed\n";
	return 0;
}
