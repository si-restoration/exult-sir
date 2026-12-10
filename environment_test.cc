/*
 *  Tests for the environment foundation's pure parts (environment_core.h). No SDL, no game files, no window.
 *  Build and run:  make check TESTS=environment_test
 */
#include "environment_core.h"

#include <iostream>
using namespace Environment_core;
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
static const char* sample = "# a comment\n"
							"fade_tiles 2\n"
							"snow_fill 10\nsnow_melt 20\nwet_fill 5\nwet_dry 10\n"
							"region 0 100 100 199 199 north\n"
							"region 0 150 150 160 160 inn 20-6   # inside the first; the first row wins\n"
							"region 0 300 300 310 310 night 20-6\n"
							"window 100 * south 255 200 120 80\n"
							"window 100 3 east 10 20 30\n"
							"material stone 50 *\nmaterial wood 50 2\nmaterial water 60 0\n";

static void test_parse() {
	Data        d;
	std::string err;
	CHECK(Parse(sample, d, &err));
	CHECK(d.fade_tiles == 2);
	CHECK(d.regions.size() == 3 && d.windows.size() == 2 && d.material_rows == 3);
	CHECK(d.rates.snow_fill_s == 10.0f && d.rates.wet_dry_s == 10.0f);
	CHECK(!d.empty());
	Data empty;
	CHECK(Parse("", empty) && empty.empty());
	CHECK(Parse("# only a comment\n\n", empty) && empty.empty());
	// Bad lines leave nothing behind and say which line.
	CHECK(!Parse("fade_tiles 2\nmaterial lava 1 *\n", d, &err) && d.empty() && err.rfind("line 2", 0) == 0);
	CHECK(!Parse("fade_tiles 9\n", d, &err));
	CHECK(!Parse("region 0 5 5 1 1 x\n", d, &err));
	CHECK(!Parse("window 1 * up 1 2 3\n", d, &err));
	CHECK(!Parse("window 1 * east 1 2 300\n", d, &err));
	CHECK(!Parse("region 0 1 1 2 2 x 25-3\n", d, &err));
	CHECK(!Parse("wibble 3\n", d, &err));
	CHECK(!Parse("snow_fill 0\n", d, &err));
}

static void test_lookups() {
	Data d;
	CHECK(Parse(sample, d));
	const Region* r = Region_at(d, 0, 120, 120, 12);
	CHECK(r && r->name == "north");
	r = Region_at(d, 0, 155, 155, 22);    // First match wins.
	CHECK(r && r->name == "north");
	CHECK(!Region_at(d, 1, 120, 120, 12));                                   // Other map.
	CHECK(!Region_at(d, 0, 99, 120, 12));                                    // Just outside.
	CHECK(Region_at(d, 0, 199, 199, 0));                                     // Corners included.
	CHECK(!Region_at(d, 0, 305, 305, 12));                                   // Night row, noon.
	CHECK(Region_at(d, 0, 305, 305, 23) && Region_at(d, 0, 305, 305, 5));    // Wraps midnight.
	CHECK(!Region_at(d, 0, 305, 305, 6) && Region_at(d, 0, 305, 305, 20));
	const Window_row* w = Window_for(d, 100, 3);
	CHECK(w && w->facing == Facing::east && w->b == 30 && w->strength == 100);
	w = Window_for(d, 100, 4);
	CHECK(w && w->facing == Facing::south && w->strength == 80);
	CHECK(!Window_for(d, 101, 0));
	CHECK(Material_for(d, 50, 2) == Material::wood);
	CHECK(Material_for(d, 50, 7) == Material::stone);
	CHECK(Material_for(d, 60, 0) == Material::water && Material_for(d, 60, 1) == Material::unknown);
	CHECK(Material_for(d, 9, 0) == Material::unknown);
	Data none;
	CHECK(!Region_at(none, 0, 1, 1, 1) && !Window_for(none, 1, 1) && Material_for(none, 1, 1) == Material::unknown);
	Material m;
	CHECK(Material_from_name("glass", m) && m == Material::glass && !Material_from_name("unknown", m));
}

// A 7 x 5 x 6 cell block, all clear; set puts a cell.
struct Block {
	int                  sx = 7, sy = 5, sz = 6;
	std::vector<uint8_t> rg = std::vector<uint8_t>(7 * 5 * 6 * 2, 0);

	void set(int x, int y, int z, uint8_t opacity, uint8_t flags) {
		const size_t i = (static_cast<size_t>(z) * sy + y) * sx + x;
		rg[i * 2]      = opacity;
		rg[i * 2 + 1]  = flags;
	}

	Cells cells() const {
		return Cells{rg.data(), sx, sy, sz};
	}
};

static void test_roof() {
	Block b;
	// A house: walls (solid lifts 0 to 3) round x 1..3, y 1..3, a roof at lift 4 over all of it.
	for (int x = 1; x <= 3; x++) {
		for (int y = 1; y <= 3; y++) {
			const bool wall = x == 1 || x == 3 || y == 1 || y == 3;
			for (int z = 0; z < 4 && wall; z++) {
				b.set(x, y, z, 255, 0x01);
			}
			b.set(x, y, 4, 255, cell_flag_roof | 0x01);
		}
	}
	// A tree crown, a porch (a solid slab at lift 3 over clear ground) and a lone wall.
	b.set(5, 0, 3, 255, cell_flag_canopy);
	b.set(5, 4, 3, 255, 0x01);
	b.set(6, 2, 0, 255, 0x01);
	b.set(6, 2, 1, 255, 0x01);
	std::vector<uint8_t> cols;
	Classify_columns(b.cells(), Roof_params(), cols);
	CHECK(cols.size() == 35);
	auto at = [&](int x, int y) {
		return cols[static_cast<size_t>(y) * 7 + x];
	};
	CHECK(at(2, 2) == col_roof);    // The room.
	CHECK(at(1, 1) == col_roof);    // A wall column under the roof.
	CHECK(at(0, 0) == 0 && at(4, 4) == 0);
	CHECK(at(5, 0) == col_canopy && !(at(5, 0) & col_shelter));
	CHECK(at(5, 4) == col_ceiling);    // The porch.
	CHECK(at(6, 2) == 0);              // A wall with nothing over it, and nothing clear under it.
	Roof_params high;
	high.min_ceiling_lift = 4;
	Classify_columns(b.cells(), high, cols);
	CHECK(at(5, 4) == 0);
	// Fade: radius 0 is a hard mask, radius 1 grades the edge.
	Classify_columns(b.cells(), Roof_params(), cols);
	std::vector<uint8_t> soft;
	Fade_shelter(cols, 7, 5, 0, soft);
	CHECK(soft[2 * 7 + 2] == 255 && soft[0] == 0);
	Fade_shelter(cols, 7, 5, 1, soft);
	CHECK(soft[2 * 7 + 2] == 255);                          // The room's middle: all nine tiles sheltered.
	CHECK(soft[0] == 28);                                   // Corner: one of nine.
	CHECK(soft[2 * 7 + 4] > 0 && soft[2 * 7 + 4] < 255);    // Just outside the east wall.
	CHECK(soft[2 * 7 + 5] < soft[2 * 7 + 4] || soft[2 * 7 + 5] == soft[2 * 7 + 4]);
	// No cells, bad sizes.
	Classify_columns(Cells{}, Roof_params(), cols);
	CHECK(cols.empty());
	Fade_shelter(cols, 0, 0, 3, soft);
	CHECK(soft.empty());
	// Only canopy: nothing sheltered.
	Block t;
	t.set(3, 2, 3, 255, cell_flag_canopy);
	Classify_columns(t.cells(), Roof_params(), cols);
	Fade_shelter(cols, 7, 5, 2, soft);
	CHECK(soft[2 * 7 + 3] == 0);
	// A thin cover (opacity below the threshold) is no roof.
	Block thin;
	thin.set(3, 2, 4, 100, cell_flag_roof);
	Classify_columns(thin.cells(), Roof_params(), cols);
	CHECK(cols[2 * 7 + 3] == 0);
}

static void test_weather() {
	Rates r;
	r.snow_fill_s = 10;
	r.snow_melt_s = 20;
	r.wet_fill_s  = 5;
	r.wet_dry_s   = 10;
	Weather_state s;
	Weather_input in;
	in.wind = 150;
	Weather_step(s, in, r, 100.0f);    // Dry and calm: nothing changes.
	CHECK(s.snow == 0.0f && s.wet == 0.0f && s.wind == 150 && !s.raining);
	in.snow = true;
	Weather_step(s, in, r, 5.0f);
	CHECK(s.snow > 0.49f && s.snow < 0.51f && s.snowing && s.wet == 0.0f);
	Weather_step(s, in, r, 50.0f);    // Clamped at 1.
	CHECK(s.snow == 1.0f);
	in.snow = false;
	Weather_step(s, in, r, 10.0f);    // Half melts.
	CHECK(s.snow > 0.49f && s.snow < 0.51f && !s.snowing);
	in.rain = true;
	Weather_step(s, in, r, 5.0f);    // Wet fills; snow melts twice as fast in rain (0.5 gone in 5 s).
	CHECK(s.wet == 1.0f && s.raining && s.snow < 0.01f);
	in.rain = false;
	Weather_step(s, in, r, 5.0f);
	CHECK(s.wet > 0.49f && s.wet < 0.51f);
	Weather_step(s, in, r, -3.0f);    // A backwards or zero step changes nothing but the flags.
	CHECK(s.wet > 0.49f && s.wet < 0.51f);
	in.wind = 900;
	Weather_step(s, in, r, 0.0f);
	CHECK(s.wind == 200);
}

static void test_drops() {
	CHECK(Drop_shown(0, 0) && Drop_shown(0, 12345));
	for (uint32_t k = 0; k < 1000; k++) {
		CHECK(Drop_shown(0, k));
		CHECK(!Drop_shown(255, k));
	}
	int shown = 0;
	for (uint32_t k = 0; k < 10000; k++) {
		shown += Drop_shown(128, k) ? 1 : 0;
	}
	CHECK(shown >= 4500 && shown <= 5500);
	// More shelter never shows more drops.
	int prev = 10001;
	for (int s = 0; s <= 255; s += 15) {
		int n = 0;
		for (uint32_t k = 0; k < 2000; k++) {
			n += Drop_shown(static_cast<uint8_t>(s), k) ? 1 : 0;
		}
		CHECK(n <= prev);
		prev = n;
	}
	// The same key gives the same answer.
	bool same = true;
	for (uint32_t k = 0; k < 500; k++) {
		same = same && Drop_shown(100, k) == Drop_shown(100, k);
	}
	CHECK(same);
	int tx = 0, ty = 0;
	Drop_tile(0, 0, tx, ty);
	CHECK(tx == 0 && ty == 0);
	Drop_tile(7, 8, tx, ty);
	CHECK(tx == 0 && ty == 1);
	Drop_tile(803, 1599, tx, ty);
	CHECK(tx == 100 && ty == 199);
	Drop_tile(-1, -8, tx, ty);
	CHECK(tx == -1 && ty == -1);
}

int main() {
	test_parse();
	test_drops();
	test_lookups();
	test_roof();
	test_weather();
	std::cout << "environment_test: " << passed << " passed, " << failed << " failed\n";
	return failed ? 1 : 0;
}
