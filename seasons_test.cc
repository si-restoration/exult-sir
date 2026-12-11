/*
 *  seasons_test.cc - Tests for the seasons core.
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
#include "seasons_core.h"

#include <cmath>
#include <iostream>
#include <string>
using namespace Seasons;
static int failures = 0;
#define CHECK(cond)                                                                       \
	do {                                                                                  \
		if (!(cond)) {                                                                    \
			std::cerr << __FILE__ << ':' << __LINE__ << ": CHECK failed: " #cond << '\n'; \
			++failures;                                                                   \
		}                                                                                 \
	} while (0)

static bool near(float a, float b, float eps = 0.01f) {
	return std::fabs(a - b) <= eps;
}

static const char* sample
		= "season_days 30\nstart_day 0\nswing 0\ntemp south 10 20 10 0\ntemp north -10 -2 -10 -20\n"
		  "north_strength 80 40 80 100\ngrade spring look_a 100\ngrade summer look_b 90\ngrade winter look_w 100\n"
		  "line 0 100\nline 100 200\nline 300 200\n";

static Data parse(const std::string& text, std::string* error = nullptr) {
	Data d;
	Parse(text, d, error);
	return d;
}

static void test_parse() {
	std::string error;
	Data        d;
	CHECK(Parse(sample, d, &error));
	CHECK(!d.empty() && d.season_days == 30 && d.year_days() == 120);
	CHECK(d.south[1] == 20.0f && d.north[3] == -20.0f && d.north_strength[1] == 40);
	CHECK(d.grade[1].look == "look_b" && d.grade[1].percent == 90 && d.grade[2].look.empty());
	CHECK(d.line.size() == 3);
	Data none;
	CHECK(Parse("", none, &error) && none.empty());
	CHECK(Parse("# only a comment\n", none, &error) && none.empty());
	// A bad line ignores the whole file.
	const char* bad[] = {"season_days 0\n",
						 "season_days 30\nbogus 1\n",
						 "temp east 1 2 3 4\n",
						 "temp south 1 2 3\n",
						 "grade monsoon x\n",
						 "grade summer ../x\n",
						 "grade summer x 120\n",
						 "line 10 5\nline 10 6\n",
						 "north_strength 1 2 3 101\n",
						 "swing 50\n",
						 "start_day -1\n"};
	for (const char* text : bad) {
		Data x;
		x.season_days = 99;
		std::string e;
		CHECK(!Parse(text, x, &e));
		CHECK(x.empty() && x.season_days == 30);
		CHECK(e.rfind("SEASONS: ignored, line ", 0) == 0);
	}
	CHECK(!parse("season_days 30\nbogus 1\n").rows);
}

static void test_calendar() {
	const Data d = parse(sample);
	CHECK(Day_of_year(d, 0) == 0 && Day_of_year(d, 119) == 119 && Day_of_year(d, 120) == 0 && Day_of_year(d, 125) == 5);
	CHECK(Season_of(d, 0) == Season::spring && Season_of(d, 29) == Season::spring && Season_of(d, 30) == Season::summer);
	CHECK(Season_of(d, 60) == Season::autumn && Season_of(d, 90) == Season::winter && Season_of(d, 119) == Season::winter);
	const Data shifted = parse("start_day 100\nseason_days 30\n");
	CHECK(Day_of_year(shifted, 0) == 100 && Day_of_year(shifted, 20) == 0);
	CHECK(At(shifted, 0, 0, 0, 0, 5000, 5000).season == Season::winter);
	CHECK(Day_of_year(d, -1) == 119);    // Never negative.
	const State s = At(d, 250, 12, 0, 0, 0, 3000);
	CHECK(s.day_of_year == 10 && s.season_day == 10 && s.year == 2 && s.season == Season::spring);
	const Data tune = parse("season_days 10\n");
	CHECK(tune.year_days() == 40 && Season_of(tune, 39) == Season::winter && Season_of(tune, 10) == Season::summer);
}

static void test_north() {
	const Data d = parse(sample);
	CHECK(near(Line_y(d, 0), 100) && near(Line_y(d, 50), 150) && near(Line_y(d, 100), 200) && near(Line_y(d, 500), 200));
	CHECK(near(Line_y(d, -5), 100));
	CHECK(near(Line_y(parse("swing 3\n"), 10), -1));
	CHECK(Is_north(d, 0, 50, 150) && Is_north(d, 0, 50, 10) && !Is_north(d, 0, 50, 151));
	CHECK(!Is_north(d, 1, 50, 10));                     // Other maps never.
	CHECK(!Is_north(parse("swing 3\n"), 0, 50, 10));    // No line, no north.
	const State north = At(d, 45, 12, 0, 0, 50, 10);    // Summer.
	CHECK(north.north && north.season == Season::summer && north.climate_season == Season::winter);
	const State south = At(d, 45, 12, 0, 0, 50, 900);
	CHECK(!south.north && south.climate_season == Season::summer);
	CHECK(!At(d, 45, 12, 0, 1, 50, 10).world);
}

static void test_temperature() {
	const Data d = parse(sample);
	// The middle of each season has the table's value (swing 0).
	CHECK(near(At(d, 14, 12, 0, 0, 0, 900).temperature, 10.0f, 0.2f) || near(At(d, 15, 0, 0, 0, 0, 900).temperature, 10.0f, 0.2f));
	CHECK(near(At(d, 45, 0, 0, 0, 0, 900).temperature, 20.0f, 0.2f));
	CHECK(near(At(d, 75, 0, 0, 0, 0, 900).temperature, 10.0f, 0.2f));
	CHECK(near(At(d, 105, 0, 0, 0, 0, 900).temperature, 0.0f, 0.2f));
	CHECK(near(At(d, 45, 0, 0, 0, 0, 10).temperature, -2.0f, 0.2f));    // North, summer: less harsh.
	CHECK(near(At(d, 105, 0, 0, 0, 0, 10).temperature, -20.0f, 0.2f));
	// Smooth over the year: the day to day change is small and the wrap from winter to spring has no jump.
	float last  = At(d, 0, 0, 0, 0, 0, 900).temperature;
	float worst = 0.0f;
	for (int h = 1; h <= 120 * 24; h++) {
		const float t = At(d, h / 24, h % 24, 0, 0, 0, 900).temperature;
		worst         = std::fmax(worst, std::fabs(t - last));
		last          = t;
	}
	CHECK(worst < 0.5f);
	CHECK(near(At(d, 119, 23, 59, 0, 0, 900).temperature, At(d, 120, 0, 0, 0, 0, 900).temperature, 0.05f));
	// The coldest hour is 04:00 and the warmest 16:00, swing apart.
	const Data swing = parse("swing 10\ntemp south 10 10 10 10\n");
	CHECK(near(At(swing, 3, 4, 0, 0, 0, 900).temperature, 5.0f) && near(At(swing, 3, 16, 0, 0, 0, 900).temperature, 15.0f));
	CHECK(near(At(swing, 3, 10, 0, 0, 0, 900).temperature, 10.0f));
	// Defaults without temp rows: summer warmer than winter.
	const Data def = parse("season_days 30\n");
	CHECK(At(def, 45, 12, 0, 0, 0, 900).temperature > At(def, 105, 12, 0, 0, 0, 900).temperature);
}

static void test_look() {
	const Data d = parse(sample);
	Look       l = Look_for(d, At(d, 5, 12, 0, 0, 0, 900));    // Spring, south.
	CHECK(l.name == "look_a" && l.strength == 100);
	l = Look_for(d, At(d, 45, 12, 0, 0, 0, 900));    // Summer, south.
	CHECK(l.name == "look_b" && l.strength == 90);
	l = Look_for(d, At(d, 75, 12, 0, 0, 0, 900));    // Autumn has no grade.
	CHECK(l.name.empty() && l.strength == 0);
	// The north has the winter look all year, less in summer.
	l = Look_for(d, At(d, 45, 12, 0, 0, 0, 10));
	CHECK(l.name == "look_w" && l.strength == 40);
	l = Look_for(d, At(d, 5, 12, 0, 0, 0, 10));
	CHECK(l.name == "look_w" && l.strength == 80);
	l = Look_for(d, At(d, 105, 12, 0, 0, 0, 10));
	CHECK(l.name == "look_w" && l.strength == 100);
	// Away from the world map there is no look.
	CHECK(Look_for(d, At(d, 105, 12, 0, 1, 0, 10)).name.empty());
}

int main() {
	test_parse();
	test_calendar();
	test_north();
	test_temperature();
	test_look();
	if (failures) {
		std::cerr << failures << " check(s) failed\n";
		return 1;
	}
	std::cout << "seasons_test: all checks passed\n";
	return 0;
}
