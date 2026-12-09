/*
 *  sun_tint_test.cc - Unit tests for the sun tint ramp and palette pass.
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
#include "sun_tint.h"

#include <cmath>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <sstream>
using namespace Sun_tint;
static int failures = 0;
#define CHECK(cond)                                                                       \
	do {                                                                                  \
		if (!(cond)) {                                                                    \
			std::cerr << __FILE__ << ':' << __LINE__ << ": CHECK failed: " #cond << '\n'; \
			++failures;                                                                   \
		}                                                                                 \
	} while (0)

static Ramp parse(const std::string& text, std::vector<std::string>* warnings = nullptr) {
	std::istringstream in(text);
	return load(in, warnings);
}

static float luma(const Rgb& c) {
	return 0.299f * c.r + 0.587f * c.g + 0.114f * c.b;
}

static bool near(float a, float b, float eps = 0.002f) {
	return std::fabs(a - b) <= eps;
}

static void test_parse() {
	CHECK(parse("").empty());
	CHECK(parse("# nothing\n\n").empty());
	std::vector<std::string> warnings;
	const Ramp               r = parse(
            "sun hour=6 r=112 g=92 b=72  # dawn\nsun hour=0 r=86 g=94 b=116\nshade hour=12 r=92 g=97 b=110\novercast keep=25\nfog "
						  "keep=10\nsun hour=30 r=1 g=1 b=1\nsun hour=3 r=1\nbogus x=1\nsun hour=a r=1 g=1 b=1\n",
            &warnings);
	CHECK(r.sun.size() == 2);
	CHECK(r.sun[0].hour == 0.0f && r.sun[1].hour == 6.0f);    // Sorted.
	CHECK(r.shade.size() == 1);
	CHECK(near(r.overcast_keep, 0.25f) && near(r.fog_keep, 0.10f));
	CHECK(warnings.size() == 4);
}

static void test_sample() {
	const Ramp r = parse("sun hour=6 r=120 g=100 b=80\nsun hour=18 r=100 g=100 b=100\n");
	CHECK(near(sample(r.sun, 6, 0).r, 1.2f));
	CHECK(near(sample(r.sun, 12, 0).r, 1.1f));    // Halfway.
	CHECK(near(sample(r.sun, 12, 30).r, 1.1f - 0.2f * 0.5f / 12.0f));
	CHECK(near(sample(r.sun, 18, 0).r, 1.0f));
	// Round the clock: 18:00 to 06:00 runs from 1.0 to 1.2; midnight is halfway.
	CHECK(near(sample(r.sun, 0, 0).r, 1.1f));
	CHECK(near(sample(r.sun, 23, 59).r, 1.1f, 0.01f));
	CHECK(sample({}, 12, 0).neutral());
	const Ramp one = parse("sun hour=12 r=120 g=100 b=80\n");
	CHECK(near(sample(one.sun, 3, 0).r, 1.2f) && near(sample(one.sun, 20, 0).b, 0.8f));
	// No hour jumps by more than the rows' step per minute (smooth).
	float last = sample(r.sun, 0, 0).r;
	for (int m = 1; m < 24 * 60; m++) {
		const float v = sample(r.sun, m / 60, m % 60).r;
		CHECK(std::fabs(v - last) < 0.001f);
		last = v;
	}
}

static void test_finish() {
	const Rgb warm{1.12f, 0.92f, 0.72f};
	for (const float s : {0.3f, 0.6f, 1.0f}) {
		const Rgb t = finish(warm, s, 1.0f);
		CHECK(near(luma(t), 1.0f, 0.0005f));
		CHECK(t.r > 1.0f && t.b < 1.0f);
	}
	CHECK(finish(warm, 0.0f, 1.0f).neutral() || near(luma(finish(warm, 0.0f, 1.0f)), 1.0f));
	CHECK(near(finish(warm, 0.0f, 1.0f).r, 1.0f, 0.0001f) && near(finish(warm, 0.0f, 1.0f).b, 1.0f, 0.0001f));
	// Strength scales the distance: more strength, more colour.
	CHECK(finish(warm, 1.0f, 1.0f).r > finish(warm, 0.6f, 1.0f).r);
	CHECK(finish(warm, 0.6f, 1.0f).r > finish(warm, 0.3f, 1.0f).r);
	// Weather keeps a share of it.
	CHECK(finish(warm, 1.0f, 0.4f).r < finish(warm, 1.0f, 1.0f).r);
	CHECK(near(finish(warm, 1.0f, 0.0f).r, 1.0f, 0.0001f));
}

static void test_tint_at() {
	const Ramp r = parse(
			"sun hour=0 r=100 g=100 b=100\nsun hour=12 r=120 g=100 b=80\nshade hour=0 r=90 g=100 b=110\novercast keep=50\nfog "
			"keep=20\n");
	const Rgb sun   = tint_at(r, false, 12, 0, 1.0f, false, false);
	const Rgb shade = tint_at(r, true, 12, 0, 1.0f, false, false);
	const Rgb cloud = tint_at(r, false, 12, 0, 1.0f, true, false);
	const Rgb fog   = tint_at(r, false, 12, 0, 1.0f, false, true);
	const Rgb both  = tint_at(r, false, 12, 0, 1.0f, true, true);
	CHECK(sun.r > 1.0f && sun.b < 1.0f);
	CHECK(shade.b > 1.0f && shade.r < 1.0f);
	CHECK(cloud.r < sun.r && cloud.r > 1.0f);
	CHECK(fog.r < cloud.r);
	CHECK(near(both.r, fog.r));    // The stronger weather wins; they do not stack.
	// With no shade rows, shade is the sun's colour.
	const Ramp sun_only = parse("sun hour=12 r=120 g=100 b=80\n");
	CHECK(near(tint_at(sun_only, true, 12, 0, 1.0f, false, false).r, tint_at(sun_only, false, 12, 0, 1.0f, false, false).r));
}

static void test_palette() {
	// A ramp of greys and some colours, 6-bit, away from the clamp.
	uint8_t in[768];
	for (int i = 0; i < 256; i++) {
		const int v   = i * 40 / 255;
		in[3 * i]     = static_cast<uint8_t>(v);
		in[3 * i + 1] = static_cast<uint8_t>(v);
		in[3 * i + 2] = static_cast<uint8_t>(v);
	}
	uint8_t out[768];
	auto    total = [](const uint8_t* p) {
        long sum = 0;
        for (int i = 1; i < 256; i++) {
            sum += 299 * p[3 * i] + 587 * p[3 * i + 1] + 114 * p[3 * i + 2];
        }
        return sum;
	};
	const Ramp r = parse("sun hour=12 r=112 g=92 b=72\n");
	for (const float s : {0.3f, 0.6f, 1.0f}) {
		const Rgb t = tint_at(r, false, 12, 0, s, false, false);
		apply_palette(in, t, out);
		const double change
				= std::fabs(static_cast<double>(total(out)) - static_cast<double>(total(in))) / static_cast<double>(total(in));
		CHECK(change < 0.02);    // Criterion 1: within 2% of the untinted frame.
		CHECK(out[0] == in[0] && out[1] == in[1] && out[2] == in[2]);
	}
	// Neutral is the identity; nothing leaves 0..63.
	apply_palette(in, Rgb{}, out);
	bool same = true;
	for (int i = 0; i < 768; i++) {
		same = same && out[i] == in[i];
	}
	CHECK(same);
	uint8_t bright[768];
	for (int i = 0; i < 768; i++) {
		bright[i] = 63;
	}
	apply_palette(bright, Rgb{1.5f, 1.0f, 0.5f}, out);
	CHECK(out[3] == 63 && out[5] < out[3]);    // Clamped at 63, never wrapped.
	int fixed[3];
	to_fixed(Rgb{1.0f, 0.5f, 2.0f}, fixed);
	CHECK(fixed[0] == 256 && fixed[1] == 128 && fixed[2] == 512);
}

// The ramp the Edition ships (data/sun_tint.txt, passed as argv[1] when given).
static void test_shipped(const char* path) {
	std::ifstream in(path);
	CHECK(in.good());
	std::vector<std::string> warnings;
	const Ramp               r = load(in, &warnings);
	CHECK(warnings.empty());
	CHECK(!r.sun.empty() && !r.shade.empty());
	// Gold at dawn and dusk, neutral at noon, cool at night, and the shade cool by day.
	const Rgb dawn  = tint_at(r, false, 6, 0, 1.0f, false, false);
	const Rgb noon  = tint_at(r, false, 12, 0, 1.0f, false, false);
	const Rgb dusk  = tint_at(r, false, 19, 0, 1.0f, false, false);
	const Rgb night = tint_at(r, false, 23, 0, 1.0f, false, false);
	CHECK(dawn.r > 1.05f && dawn.b < 0.9f);
	CHECK(dusk.r > 1.05f && dusk.b < 0.9f);
	CHECK(near(noon.r, 1.0f, 0.01f) && near(noon.b, 1.0f, 0.01f));
	CHECK(night.b > 1.05f && night.r < 0.95f);
	const Rgb shade = tint_at(r, true, 12, 0, 1.0f, false, false);
	CHECK(shade.b > 1.05f && shade.r < 0.95f);
	for (int m = 0; m < 24 * 60; m++) {
		CHECK(near(luma(tint_at(r, false, m / 60, m % 60, 0.6f, false, false)), 1.0f, 0.0005f));
		CHECK(near(luma(tint_at(r, true, m / 60, m % 60, 1.0f, true, true)), 1.0f, 0.0005f));
	}
}

int main(int argc, char** argv) {
	test_parse();
	test_sample();
	test_finish();
	test_tint_at();
	test_palette();
	// The shipped ramp: argv[1], else data/sun_tint.txt from the source directory when it is there.
	const char* shipped = argc > 1 ? argv[1] : "data/sun_tint.txt";
	if (argc > 1 || std::ifstream(shipped).good()) {
		test_shipped(shipped);
	}
	if (failures) {
		std::cerr << "sun_tint_test: " << failures << " failure(s)\n";
		return EXIT_FAILURE;
	}
	std::cout << "sun_tint_test: all passed\n";
	return EXIT_SUCCESS;
}
