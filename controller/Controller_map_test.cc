/*
 *  Tests for the gamepad map parser and the pad arithmetic. No SDL, no game
 *  files, no window.
 *  Build and run:  make -C controller check
 */
#include "Controller_map.h"
#include "Pad_logic.h"

#include <cmath>
#include <iostream>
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

static bool approx(float a, float b, float eps = 0.001F) {
	return std::fabs(a - b) <= eps;
}

static void test_buttons() {
	Pad_button::Id id;
	CHECK(Pad_button::from_name("a", id) && id == Pad_button::A);
	CHECK(Pad_button::from_name("VIEW", id) && id == Pad_button::View);
	CHECK(Pad_button::from_name("rt", id) && id == Pad_button::RT);
	CHECK(!Pad_button::from_name("LT", id));    // the left trigger is a modifier
	CHECK(!Pad_button::from_name("", id));
	CHECK(!Pad_button::from_name("Z", id));
	CHECK(Pad_button::key_token(Pad_button::LB) == "PAD_LB");
	for (int i = 0; i < Pad_button::Count; i++) {
		Pad_button::Id back;
		CHECK(Pad_button::from_name(Pad_button::name(static_cast<Pad_button::Id>(i)), back) && back == i);
	}
}

static void test_parse_good() {
	std::vector<std::string> err;
	const auto               m = Controller_map::load(
            "# comment\n"
						  "\n"
						  "world A = PAD_DOUBLE_CLICK   # use\n"
						  "world lt+lb = pad_target_next\n"
						  "world UP = USEITEM 178 0\n"
						  "window B = CLOSE_OR_MENU\n"
						  "  radial  RB  =  PAD_PARTY_NEXT  \n"
						  "world X = CALL_USECODE 0x10 -1\n",
            err);
	CHECK(err.empty());
	CHECK(m.entries().size() == 6);
	const std::string* a = m.action_for(Pad_button::A, Pad_context::world);
	CHECK(a && *a == "PAD_DOUBLE_CLICK");
	CHECK(m.action_for(Pad_button::A, Pad_context::window) == nullptr);
	CHECK(m.action_for(Pad_button::A, Pad_context::world, true) == nullptr);    // no LT+A
	a = m.action_for(Pad_button::LB, Pad_context::world, true);
	CHECK(a && *a == "PAD_TARGET_NEXT");
	CHECK(m.action_for(Pad_button::LB, Pad_context::world, false) == nullptr);
	a = m.action_for(Pad_button::B, Pad_context::window);
	CHECK(a && *a == "CLOSE_OR_MENU");
	a = m.action_for(Pad_button::RB, Pad_context::radial);
	CHECK(a && *a == "PAD_PARTY_NEXT");
	// Parameters.
	bool found = false;
	for (const auto& e : m.entries()) {
		if (e.button == Pad_button::Up) {
			found = e.params.size() == 2 && e.params[0] == 178 && e.params[1] == 0;
		}
		if (e.button == Pad_button::X) {
			CHECK(e.params.size() == 2 && e.params[0] == 16 && e.params[1] == -1);
		}
	}
	CHECK(found);
}

static void test_parse_malformed() {
	std::vector<std::string> err;
	const auto               m = Controller_map::load(
            "world A\n"                        // no '='
            "world = PAD_CLICK\n"              // no button
            "moon A = PAD_CLICK\n"             // bad context
            "world Q = PAD_CLICK\n"            // bad button
            "world LT = PAD_CLICK\n"           // LT is not a button
            "world B =\n"                      // no action
            "world X = USEITEM abc\n"          // bad parameter
            "world Y = USEITEM 1 2 3 4 5\n"    // too many parameters
            "world A B = PAD_CLICK\n"          // two buttons
            "world MENU = GAME_MENU\n"         // the one good line
            "\x01\xff garbage line\n",         // binary noise
            err);
	CHECK(err.size() >= 10);
	CHECK(m.entries().size() == 1);
	CHECK(m.action_for(Pad_button::Menu, Pad_context::world) != nullptr);
	CHECK(!err.empty() && err[0].rfind("line 1:", 0) == 0);
	// Empty and whitespace-only text.
	std::vector<std::string> e2;
	CHECK(Controller_map::load("", e2).entries().empty() && e2.empty());
	CHECK(Controller_map::load("   \n\t\n# only a comment\n", e2).entries().empty() && e2.empty());
	// A long line and a missing final newline.
	const std::string        big(100000, 'x');
	std::vector<std::string> e3;
	CHECK(Controller_map::load("world A = " + big, e3).entries().size() == 1);
	CHECK(Controller_map::load(big, e3).entries().empty());
}

static void test_duplicates() {
	std::vector<std::string> err;
	const auto m = Controller_map::load("world A = PAD_CLICK\nworld A = PAD_DOUBLE_CLICK\nworld LT+A = QUICKSAVE\n", err);
	CHECK(err.size() == 1);
	CHECK(m.entries().size() == 2);    // the later A replaced the first; LT+A is separate
	CHECK(*m.action_for(Pad_button::A, Pad_context::world) == "PAD_DOUBLE_CLICK");
	CHECK(*m.action_for(Pad_button::A, Pad_context::world, true) == "QUICKSAVE");
}

static void test_keys_text() {
	std::vector<std::string> err;
	const auto               m = Controller_map::load(
            "world A = PAD_CLICK\nworld LT+LB = PAD_TARGET_NEXT\nworld UP = USEITEM 178 0\nwindow B = X\n", err);
	const std::string t = m.to_keys_text(Pad_context::world);
	CHECK(t == "PAD_A\tPAD_CLICK\t#-\nShift-PAD_LB\tPAD_TARGET_NEXT\t#-\nPAD_UP\tUSEITEM 178 0\t#-\n");
	CHECK(m.to_keys_text(Pad_context::window) == "PAD_B\tX\t#-\n");
	CHECK(m.to_keys_text(Pad_context::radial).empty());
	CHECK(std::string(Controller_map::context_name(Pad_context::conversation)) == "conversation");
	Pad_context c;
	CHECK(Controller_map::context_from_name("radial", c) && c == Pad_context::radial);
	CHECK(!Controller_map::context_from_name("World", c));
}

static void test_stick() {
	using namespace Pad_logic;
	CHECK(shape_stick(0.1F, 0.1F, 0.25F).x == 0);
	CHECK(shape_stick(0, 0, 0.25F).y == 0);
	Stick s = shape_stick(1, 0, 0.25F);
	CHECK(approx(s.x, 1) && approx(s.y, 0));
	s = shape_stick(0.625F, 0, 0.25F);    // halfway between the dead zone and the edge
	CHECK(approx(s.x, 0.5F));
	s = shape_stick(1, 1, 0.25F);    // a corner is longer than 1: clamped
	CHECK(approx(std::sqrt((s.x * s.x) + (s.y * s.y)), 1) && s.x > 0 && approx(s.x, s.y));
	CHECK(approx(axis_to_float(32767), 1) && approx(axis_to_float(-32768), -1) && approx(axis_to_float(0), 0));
	CHECK(approx(axis_to_float(100000), 1) && approx(axis_to_float(-100000), -1));
	// Odd dead zones do not crash or divide by zero.
	s = shape_stick(1, 0, 5.0F);
	CHECK(std::isfinite(s.x));
	s = shape_stick(1, 0, -1.0F);
	CHECK(approx(s.x, 1));
}

static void test_cursor() {
	using namespace Pad_logic;
	Step st = cursor_step({1, 0}, 200, 100);    // full push, 0.1 s
	CHECK(approx(st.dx, 20) && approx(st.dy, 0));
	st = cursor_step({0.5F, 0}, 200, 100);    // half push is a quarter as fast
	CHECK(approx(st.dx, 5));
	st = cursor_step({1, 0}, 200, 5000);    // a stalled frame counts as 100 ms
	CHECK(approx(st.dx, 20));
	st = cursor_step({0, 0}, 200, 16);
	CHECK(st.dx == 0 && st.dy == 0);
	st = cursor_step({1, 0}, 0, 16);
	CHECK(st.dx == 0);
	Cursor c = move_cursor({10, 10}, {5.5F, -20}, 320, 200);
	CHECK(approx(c.x, 15.5F) && approx(c.y, 0));
	c = move_cursor({310, 190}, {50, 50}, 320, 200);
	CHECK(approx(c.x, 319) && approx(c.y, 199));
	c = move_cursor({0, 0}, {1, 1}, 0, 0);    // an empty screen
	CHECK(approx(c.x, 0) && approx(c.y, 0));
}

static void test_targets() {
	using namespace Pad_logic;
	const auto order = order_targets({
			{7,  25},
            {3,   4},
            {9,   4},
            {5, 100}
    });
	CHECK((order == std::vector<long>{3, 9, 7, 5}));    // nearest first, ties by id
	CHECK(next_target(order, -1) == 3);                 // none chosen yet: the nearest
	CHECK(next_target(order, 3) == 9);
	CHECK(next_target(order, 7) == 5);
	CHECK(next_target(order, 5) == 3);     // wraps
	CHECK(next_target(order, 42) == 3);    // the old target left
	CHECK(next_target({}, 3) == -1);
	CHECK(next_target({8}, 8) == 8);
	CHECK(order_targets({}).empty());
}

static void test_snap() {
	using namespace Pad_logic;
	const std::vector<Point> pts = {
			{100, 100},
            {150, 100},
            {100,  40},
            { 60, 100},
            {152, 130}
    };
	const Point from{100, 100};
	CHECK(pick_snap(from, 1, 0, pts) == 1);     // east: the one at 150 (the one on the cursor is skipped)
	CHECK(pick_snap(from, 0, -1, pts) == 2);    // north
	CHECK(pick_snap(from, -1, 0, pts) == 3);    // west
	CHECK(pick_snap(from, 0, 1, pts) == -1);    // south: none inside the cone
	CHECK(pick_snap(from, 0, 0, pts) == -1);    // no direction
	CHECK(pick_snap(from, 1, 0, {}) == -1);
	// The nearer of two in the cone wins.
	CHECK(pick_snap(
				  from, 1, 0,
				  {
						  {200, 100},
                          {130, 102}
    })
		  == 1);
}

static void test_radial() {
	using namespace Pad_logic;
	CHECK(pick_radial({0, -1}, 4) == 0);           // up
	CHECK(pick_radial({1, 0}, 4) == 1);            // right
	CHECK(pick_radial({0, 1}, 4) == 2);            // down
	CHECK(pick_radial({-1, 0}, 4) == 3);           // left
	CHECK(pick_radial({0.1F, -0.1F}, 4) == -1);    // inside the middle
	CHECK(pick_radial({0, -1}, 0) == -1);
	CHECK(pick_radial({-0.05F, -1}, 4) == 0);    // just left of up is still up
	CHECK(pick_radial({0.7F, 0.7F}, 8) == 3);    // down-right of eight
}

static void test_trigger() {
	using namespace Pad_logic;
	CHECK(!trigger_state(false, 0.3F));
	CHECK(trigger_state(false, 0.6F));
	CHECK(trigger_state(true, 0.4F));    // held: stays down above the lower level
	CHECK(!trigger_state(true, 0.3F));
	CHECK(!trigger_state(false, 0.5F));    // between the levels, not yet down
}

static void test_focus_dir() {
	using namespace Pad_logic;
	// 3x3 grid of 20x20 cells, 10 apart.
	std::vector<Rect> g;
	for (int r = 0; r < 3; r++) {
		for (int c = 0; c < 3; c++) {
			g.push_back({c * 30, r * 30, 20, 20});
		}
	}
	CHECK(focus_dir(g, 4, Dir::right) == 5);
	CHECK(focus_dir(g, 4, Dir::left) == 3);
	CHECK(focus_dir(g, 4, Dir::up) == 1);
	CHECK(focus_dir(g, 4, Dir::down) == 7);
	CHECK(focus_dir(g, 0, Dir::up) == -1);    // no wrap
	CHECK(focus_dir(g, 0, Dir::left) == -1);
	CHECK(focus_dir(g, 8, Dir::right) == -1);
	CHECK(focus_dir(g, 8, Dir::down) == -1);
	CHECK(focus_dir(g, -1, Dir::down) == -1);
	CHECK(focus_dir(g, 99, Dir::down) == -1);
	// A single column.
	const std::vector<Rect> col{
			{0,  0, 100, 20},
            {0, 30, 100, 20},
            {0, 60, 100, 20}
    };
	CHECK(focus_dir(col, 0, Dir::down) == 1);
	CHECK(focus_dir(col, 1, Dir::down) == 2);
	CHECK(focus_dir(col, 2, Dir::up) == 1);
	CHECK(focus_dir(col, 1, Dir::left) == -1);
	CHECK(focus_dir(col, 1, Dir::right) == -1);
	// A wide body above a footer row: from the body, down reaches the footer
	// button nearest its centre; from a footer button up reaches the body.
	const std::vector<Rect> foot{
			{  0,   0, 300, 200},
            { 10, 210,  60,  20},
            {120, 210,  60,  20},
            {230, 210,  60,  20}
    };
	CHECK(focus_dir(foot, 0, Dir::down) == 2);
	CHECK(focus_dir(foot, 3, Dir::up) == 0);
	CHECK(focus_dir(foot, 1, Dir::right) == 2);
	CHECK(focus_dir(foot, 2, Dir::left) == 1);
	// Staggered Options page: sidebar entries on the left, rows of controls
	// on the right at slightly different heights.
	const std::vector<Rect> opt{
			{  0,  0,  80, 20},
            {  0, 25,  80, 20},
            {  0, 50,  80, 20},
            {100,  3, 200, 18},
			{100, 28, 200, 18},
            {100, 53,  90, 18},
            {200, 53, 100, 18}
    };
	CHECK(focus_dir(opt, 0, Dir::right) == 3);
	CHECK(focus_dir(opt, 1, Dir::right) == 4);
	CHECK(focus_dir(opt, 2, Dir::right) == 5);
	CHECK(focus_dir(opt, 5, Dir::right) == 6);
	CHECK(focus_dir(opt, 6, Dir::left) == 5);
	CHECK(focus_dir(opt, 4, Dir::left) == 1);
	CHECK(focus_dir(opt, 3, Dir::down) == 4);
	CHECK(focus_dir(opt, 4, Dir::down) == 6);    // nearest centre of the two controls beneath
	// A form of wide controls with a narrow toggle between them: Down walks the
	// rows one by one, the toggle is not skipped, and Left from a toggle reaches
	// the tall sidebar rather than the row beneath.
	const std::vector<Rect> form{
			{  0,   0, 200, 400},
            {250,   0, 300,  30},
            {250,  46, 300,  30},
            {490,  92,  60,  30},
            {250, 138, 300,  30},
            {250, 184, 300,  30}
    };
	CHECK(focus_dir(form, 1, Dir::down) == 2);
	CHECK(focus_dir(form, 2, Dir::down) == 3);    // the toggle
	CHECK(focus_dir(form, 3, Dir::down) == 4);
	CHECK(focus_dir(form, 4, Dir::up) == 3);
	CHECK(focus_dir(form, 3, Dir::left) == 0);
	CHECK(focus_dir(form, 5, Dir::left) == 0);
	CHECK(focus_dir(form, 0, Dir::right) == 5);    // the row of the form at the sidebar's mid height
	// An empty rectangle is never chosen.
	const std::vector<Rect> hid{
			{0,  0, 10, 10},
            {0, 20,  0,  0},
            {0, 40, 10, 10}
    };
	CHECK(focus_dir(hid, 0, Dir::down) == 2);
}

static void test_repeat() {
	using namespace Pad_logic;
	Repeat r;
	CHECK(!r.step(true, 1000));    // first call starts it
	CHECK(!r.step(true, 1300));
	CHECK(r.step(true, 1400));    // after 400 ms
	CHECK(!r.step(true, 1450));
	CHECK(r.step(true, 1520));    // every 120 ms
	CHECK(r.step(true, 1640));
	CHECK(!r.step(false, 1700));    // released
	CHECK(!r.step(true, 1800));     // starts again
	CHECK(!r.step(true, 2100));
	CHECK(r.step(true, 2200));
}

static void test_stick_dir() {
	using namespace Pad_logic;
	Dir d = Dir::up;
	CHECK(!stick_dir({0.4F, 0}, false, Dir::up, d));    // below the on level
	CHECK(stick_dir({0.6F, 0.1F}, false, Dir::up, d) && d == Dir::right);
	CHECK(stick_dir({-0.6F, 0.1F}, false, Dir::up, d) && d == Dir::left);
	CHECK(stick_dir({0.1F, -0.9F}, false, Dir::up, d) && d == Dir::up);
	CHECK(stick_dir({0.1F, 0.9F}, false, Dir::up, d) && d == Dir::down);
	CHECK(stick_dir({0.4F, 0}, true, Dir::right, d) && d == Dir::right);    // held down to 0.35
	CHECK(!stick_dir({0.3F, 0}, true, Dir::right, d));
	CHECK(stick_dir({0.5F, 0.6F}, true, Dir::right, d) && d == Dir::right);    // hysteresis keeps right
	CHECK(stick_dir({0.2F, 0.8F}, true, Dir::right, d) && d == Dir::down);
}

static void test_win_names() {
	using namespace Pad_logic;
	CHECK(win_action_from_name("FOCUS_UP") == Win_action::up);
	CHECK(win_action_from_name("CONFIRM") == Win_action::confirm);
	CHECK(win_action_from_name("TERTIARY") == Win_action::tertiary);
	CHECK(win_action_from_name("PAD_CLICK") == Win_action::none);
	CHECK(win_action_from_name("") == Win_action::none);
	for (int i = 1; i <= static_cast<int>(Win_action::tertiary); i++) {
		const auto a = static_cast<Win_action>(i);
		CHECK(win_action_from_name(win_action_name(a)) == a);
	}
}

static void test_save_name() {
	using namespace Pad_logic;
	CHECK(save_name("Avatar", 2025, 11, 30, 9, 5, 50) == "Avatar 2025-11-30 09:05");
	CHECK(save_name("", 2025, 11, 30, 9, 5, 50) == "2025-11-30 09:05");
	CHECK(save_name("A very long avatar name indeed", 2025, 11, 30, 9, 5, 30) == "A very long 2025-11-30 09:05");
	CHECK(save_name("Avatar", 2025, 11, 30, 9, 5, 11) == "2025-11-30");
	CHECK(save_name("Avatar", 2025, 11, 30, 9, 5, 0).empty());
	CHECK(save_name("Avatar", 2025, 11, 30, 9, 5, 50).size() < 50);
}

static const char* const default_window_map
		= "window UP = FOCUS_UP\nwindow DOWN = FOCUS_DOWN\nwindow LEFT = FOCUS_LEFT\nwindow RIGHT = FOCUS_RIGHT\n"
		  "window A = CONFIRM\nwindow B = BACK\nwindow LB = TAB_PREV\nwindow RB = TAB_NEXT\n"
		  "window RT = PAGE_DOWN\nwindow LT+RT = PAGE_UP\nwindow X = SECONDARY\nwindow Y = TERTIARY\n"
		  "conversation UP = FOCUS_UP\nconversation DOWN = FOCUS_DOWN\nconversation LEFT = FOCUS_LEFT\n"
		  "conversation RIGHT = FOCUS_RIGHT\nconversation A = CONFIRM\nconversation B = BACK\n"
		  "conversation LB = PAGE_UP\nconversation RB = PAGE_DOWN\nconversation RT = PAGE_DOWN\nconversation LT+RT = PAGE_UP\n";

static void test_window_map() {
	using namespace Pad_logic;
	std::vector<std::string> err;
	const auto               m = Controller_map::load(default_window_map, err);
	CHECK(err.empty());
	int bad = 0;
	for (const auto& e : m.entries()) {
		if (win_action_from_name(e.action) == Win_action::none) {
			bad++;
		}
	}
	CHECK(bad == 0);
	CHECK(m.entries().size() == 12 + 10);
	const std::string* a = m.action_for(Pad_button::A, Pad_context::window);
	CHECK(a && win_action_from_name(*a) == Win_action::confirm);
	a = m.action_for(Pad_button::RT, Pad_context::window, true);
	CHECK(a && win_action_from_name(*a) == Win_action::page_up);
	a = m.action_for(Pad_button::LB, Pad_context::conversation);
	CHECK(a && win_action_from_name(*a) == Win_action::page_up);
	// A bad window action is found by the validator.
	std::vector<std::string> err2;
	const auto               m2      = Controller_map::load("window A = PAD_CLICK\nwindow B = BACK\n", err2);
	int                      unknown = 0;
	for (const auto& e : m2.entries()) {
		if (win_action_from_name(e.action) == Win_action::none) {
			unknown++;
		}
	}
	CHECK(unknown == 1);
}

int main() {
	test_buttons();
	test_parse_good();
	test_parse_malformed();
	test_duplicates();
	test_keys_text();
	test_stick();
	test_cursor();
	test_targets();
	test_snap();
	test_radial();
	test_trigger();
	test_focus_dir();
	test_repeat();
	test_stick_dir();
	test_win_names();
	test_save_name();
	test_window_map();
	std::cout << "controller_map_test: " << passed << " passed, " << failed << " failed\n";
	return failed == 0 ? 0 : 1;
}
