/*
 *  palette_rules_test.cc - Unit tests for the palette rules parser and resolver.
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

#include "palette_rules.h"

#include <iostream>
#include <set>
#include <sstream>

using namespace Palette_rules;

static int failures = 0;

#define CHECK(cond)                                                                       \
	do {                                                                                  \
		if (!(cond)) {                                                                    \
			std::cerr << __FILE__ << ':' << __LINE__ << ": CHECK failed: " #cond << '\n'; \
			++failures;                                                                   \
		}                                                                                 \
	} while (0)

static Rules parse(const std::string& text, std::vector<std::string>* warnings = nullptr) {
	Rules              rules;
	std::istringstream in(text);
	rules.load(in, warnings);
	return rules;
}

static Context make_ctx(int hour, std::set<int> flags = {}) {
	Context ctx;
	ctx.hour = hour;
	ctx.flag = [flags](int n) {
		return flags.count(n) != 0;
	};
	return ctx;
}

static void test_empty_and_comments() {
	CHECK(parse("").empty());
	CHECK(parse("# only a comment\n\n   \n# another\n").empty());
	const Rules none;
	CHECK(!none.resolve(make_ctx(12), 0).matched);
}

static void test_last_match_wins() {
	const Rules rules = parse("slot=day palette=16\nslot=day palette=17\nslot=night palette=18\n");
	CHECK(rules.size() == 3);
	const Result day = rules.resolve(make_ctx(12), 0);
	CHECK(day.matched && day.palette == 17);
	CHECK(rules.resolve(make_ctx(12), 2).palette == 18);
	CHECK(!rules.resolve(make_ctx(12), 4).matched);    // Overcast untouched.
}

static void test_slots() {
	const Rules rules = parse("slot=dusk palette=20\nslot=fog palette=21\nslot=overcast palette=22\n");
	CHECK(rules.resolve(make_ctx(0), 1).palette == 20);    // Dawn and dusk share slot 1.
	CHECK(rules.resolve(make_ctx(0), 5).palette == 21);
	CHECK(rules.resolve(make_ctx(0), 4).palette == 22);
	// '*' covers time and weather slots, not light-spell or invisibility palettes.
	const Rules star = parse("slot=* palette=mix:0:2:40\n");
	for (const int slot : {0, 1, 2, 4, 5}) {
		CHECK(star.resolve(make_ctx(0), slot).matched);
	}
	for (const int slot : {3, 6, 7, 8, 11, 12}) {
		CHECK(!star.resolve(make_ctx(0), slot).matched);
	}
}

static void test_hours() {
	CHECK(hour_in_range(10, 10, 15) && hour_in_range(15, 10, 15));
	CHECK(!hour_in_range(9, 10, 15) && !hour_in_range(16, 10, 15));
	// Wraps past midnight.
	CHECK(hour_in_range(23, 22, 3) && hour_in_range(0, 22, 3) && hour_in_range(3, 22, 3));
	CHECK(!hour_in_range(4, 22, 3) && !hour_in_range(21, 22, 3));
	CHECK(hour_in_range(7, -1, -1));
	const Rules rules = parse("slot=day palette=16 hours=22-3\n");
	CHECK(rules.resolve(make_ctx(23), 0).matched);
	CHECK(!rules.resolve(make_ctx(12), 0).matched);
}

static void test_region_and_map() {
	const Rules rules = parse("slot=day palette=16 map=0 region=100,200,300,400\n");
	Context     ctx   = make_ctx(12);
	ctx.tx            = 100;
	ctx.ty            = 200;
	CHECK(rules.resolve(ctx, 0).matched);    // Corners are inside.
	ctx.tx = 300;
	ctx.ty = 400;
	CHECK(rules.resolve(ctx, 0).matched);
	ctx.tx = 301;
	CHECK(!rules.resolve(ctx, 0).matched);
	ctx.tx = 150;
	ctx.ty = 199;
	CHECK(!rules.resolve(ctx, 0).matched);
	ctx.ty  = 250;
	ctx.map = 1;
	CHECK(!rules.resolve(ctx, 0).matched);    // Wrong map.
}

static void test_flags() {
	const Rules rules = parse("slot=day palette=16 flag=0x2A1\nslot=night palette=17 flag=!5\n");
	CHECK(!rules.resolve(make_ctx(12), 0).matched);
	CHECK(rules.resolve(make_ctx(12, {0x2A1}), 0).matched);
	CHECK(rules.resolve(make_ctx(12), 2).matched);
	CHECK(!rules.resolve(make_ctx(12, {5}), 2).matched);
	// No flag callback at all: every flag is clear.
	Context ctx;
	CHECK(rules.resolve(ctx, 2).matched);
}

static void test_mood_and_weather() {
	const Rules rules
			= parse("slot=day palette=16 mood=3\nslot=night palette=17 weather=overcast\nslot=night palette=18 weather=fog\n");
	Context ctx = make_ctx(12);
	CHECK(!rules.resolve(ctx, 0).matched);
	ctx.mood = 3;
	CHECK(rules.resolve(ctx, 0).palette == 16);
	ctx.mood = 4;
	CHECK(!rules.resolve(ctx, 0).matched);
	CHECK(!rules.resolve(ctx, 2).matched);    // Clear.
	ctx.weather = weather_overcast;
	CHECK(rules.resolve(ctx, 2).palette == 17);
	ctx.weather = weather_fog;
	CHECK(rules.resolve(ctx, 2).palette == 18);
}

static void test_mix() {
	const Rules rules = parse("slot=day palette=mix:0:2:55\nslot=night palette=mix:0:2:0\nslot=dusk palette=mix:0:2:100\n"
							  "slot=fog palette=mix:0:2:101\nslot=overcast palette=mix:0:256:10\nslot=* palette=mix:0:2\n");
	CHECK(rules.size() == 3);
	const Result day = rules.resolve(make_ctx(0), 0);
	CHECK(is_mix(day.palette) && mix_a(day.palette) == 0 && mix_b(day.palette) == 2 && mix_pct(day.palette) == 55);
	CHECK(rules.resolve(make_ctx(0), 2).palette == 0);    // 0 percent is palette A.
	CHECK(rules.resolve(make_ctx(0), 1).palette == 2);    // 100 percent is palette B.
	CHECK(!is_mix(0) && !is_mix(255) && !is_mix(2));
}

static void test_fade_dim_and_palette_range() {
	const Rules  r   = parse("slot=day palette=16 fade=20 dim=25\n");
	const Result res = r.resolve(make_ctx(0), 0);
	CHECK(res.fade == 20 && res.dim == 25);
	CHECK(parse("slot=day palette=256\n").empty());
	CHECK(parse("slot=day palette=-1\n").empty());
}

static void test_bad_lines() {
	std::vector<std::string> warnings;
	const Rules              rules
			= parse("slot=day palette=16\n"
					"this is not a rule\n"
					"slot=day\n"
					"slot=noon palette=3\n"
					"slot=day palette=17 hours=25-3\n"
					"slot=day palette=17 bogus=1\n"
					"slot=night palette=18   # trailing comment\n",
					&warnings);
	CHECK(rules.size() == 2);    // The good lines before and after survive.
	CHECK(warnings.size() == 5);
	CHECK(rules.resolve(make_ctx(0), 2).palette == 18);
	CHECK(rules.resolve(make_ctx(0), 0).palette == 16);
	// CRLF files are fine.
	CHECK(parse("slot=day palette=16\r\n").size() == 1);
}

int main() {
	test_empty_and_comments();
	test_last_match_wins();
	test_slots();
	test_hours();
	test_region_and_map();
	test_flags();
	test_mood_and_weather();
	test_mix();
	test_fade_dim_and_palette_range();
	test_bad_lines();
	if (failures) {
		std::cerr << failures << " check(s) failed\n";
		return 1;
	}
	std::cout << "palette_rules_test: all checks passed\n";
	return 0;
}
