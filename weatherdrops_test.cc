/*
 *  Tests for the larger rain and snow pass (weatherdrops.h). No SDL, no game files, no window.
 *  Build and run:  make check TESTS=weatherdrops_test
 */
#include "weatherdrops.h"

#include <iostream>

using namespace Weather_drops;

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

static View view() {
	View v;
	v.w        = 320;
	v.h        = 200;
	v.scroll_x = 1000;
	v.scroll_y = 2000;
	return v;
}

static void test_stock() {
	Settings s;
	CHECK(s.is_stock());
	s.size = Size::larger;
	CHECK(!s.is_stock());
	s      = Settings();
	s.wind = 90;
	CHECK(!s.is_stock());
	s          = Settings();
	s.splashes = true;    // splashes need a larger size, so alone they leave the stock drops
	CHECK(s.is_stock());
}

static void test_stamps() {
	for (const Kind kind : {Kind::rain, Kind::snow}) {
		for (const Size size : {Size::classic, Size::larger, Size::large}) {
			for (const int speed : {25, 100, 300}) {
				for (const int wind : {0, 100, 200}) {
					Settings s;
					s.size     = size;
					s.speed    = speed;
					s.wind     = wind;
					s.splashes = true;
					Field f(7);
					f.step(kind, s, view(), 50);
					const int reach = Field::reach(kind, s);
					for (int tick = 0; tick < 40; tick++) {
						f.step(kind, s, view(), 50);
						for (const Drop& d : f.all()) {
							Stamp     out[max_stamps];
							const int n = Field::stamps(kind, s, d, out);
							CHECK(n >= 1 && n <= max_stamps);
							for (int i = 0; i < n; i++) {
								CHECK(out[i].dx >= -reach && out[i].dx <= reach && out[i].dy >= -reach && out[i].dy <= reach);
								CHECK(out[i].frame >= 3 && out[i].frame <= 20);
							}
						}
					}
				}
			}
		}
	}
}

static void test_sizes() {
	Settings s;
	Drop     d;
	Stamp    out[max_stamps];
	CHECK(Field::stamps(Kind::snow, s, d, out) == 1);    // Classic flake: one pixel
	s.size           = Size::larger;
	const int larger = Field::stamps(Kind::snow, s, d, out);
	s.size           = Size::large;
	const int large  = Field::stamps(Kind::snow, s, d, out);
	CHECK(larger == 5);
	CHECK(large > larger);
	s                     = Settings();
	s.size                = Size::larger;
	const int rain_larger = Field::stamps(Kind::rain, s, d, out);
	CHECK(rain_larger >= 4);
	CHECK(out[0].frame == rain_bright_frame);    // the head is the brightest pixel
	s.size = Size::large;
	CHECK(Field::stamps(Kind::rain, s, d, out) > rain_larger);
}

static void test_motion() {
	Settings s;
	CHECK(Field::step_x16(Kind::rain, s) == 96 && Field::step_y16(Kind::rain, s) == 96);    // stock: 6 px both ways
	CHECK(Field::step_x16(Kind::snow, s) == 16 && Field::step_y16(Kind::snow, s) == 16);
	s.wind = 0;
	CHECK(Field::step_x16(Kind::rain, s) == 0);
	s       = Settings();
	s.speed = 50;
	CHECK(Field::step_y16(Kind::rain, s) == 48);
	// Same seed, same drops.
	s.size = Size::large;
	Field a(3), b(3);
	for (int i = 0; i < 20; i++) {
		a.step(Kind::rain, s, view(), 100);
		b.step(Kind::rain, s, view(), 100);
	}
	bool same = a.all().size() == b.all().size();
	for (size_t i = 0; same && i < a.all().size(); i++) {
		same = a.all()[i].x16 == b.all()[i].x16 && a.all()[i].y16 == b.all()[i].y16;
	}
	CHECK(same);
	// Drops keep to the view: after many ticks every drop is near it.
	for (int i = 0; i < 200; i++) {
		a.step(Kind::rain, s, view(), 100);
	}
	int outside = 0;
	for (const Drop& d : a.all()) {
		const int x = d.x16 / 16, y = d.y16 / 16;
		if (x < 1000 - 400 || x > 1000 + 320 + 40 || y < 2000 - 60 || y > 2000 + 200) {
			outside++;
		}
	}
	CHECK(outside == 0);
}

static void test_splashes() {
	Settings s;
	s.size     = Size::larger;
	s.splashes = true;
	Field f(11);
	f.step(Kind::rain, s, view(), 100);
	int splashing = 0;
	for (int tick = 0; tick < 60; tick++) {
		f.step(Kind::rain, s, view(), 100);
		for (const Drop& d : f.all()) {
			if (d.splash >= 0) {
				splashing++;
				Stamp     out[max_stamps];
				const int n = Field::stamps(Kind::rain, s, d, out);
				CHECK(n >= 4);
			}
		}
	}
	CHECK(splashing > 0);
	// Without the option there are none.
	s.splashes = false;
	Field g(11);
	for (int tick = 0; tick < 60; tick++) {
		g.step(Kind::rain, s, view(), 100);
		for (const Drop& d : g.all()) {
			CHECK(d.splash < 0);
		}
	}
}

int main() {
	test_stock();
	test_stamps();
	test_sizes();
	test_motion();
	test_splashes();
	std::cout << "weatherdrops_test: " << passed << " passed, " << failed << " failed\n";
	return failed ? 1 : 0;
}
