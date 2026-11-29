/*
 *  Tests for Sound_map. No game files, no window.
 *  Build and run:  make audio/sound_map_test && audio/sound_map_test
 */

#include "sound_categories.h"
#include "sound_map.h"

#include <iostream>
#include <string>

static int passed = 0;
static int failed = 0;

#define CHECK(cond)                                                                    \
	do {                                                                               \
		if (cond) {                                                                    \
			passed++;                                                                  \
		} else {                                                                       \
			failed++;                                                                  \
			std::cerr << "FAIL line " << __LINE__ << ": " #cond << std::endl;          \
		}                                                                              \
	} while (0)

static Sfx_ctx ctx(Sfx_event e, int sfx) {
	Sfx_ctx c;
	c.event = e;
	c.sfx   = sfx;
	return c;
}

static int load(const std::string& text, const char* game = "si") {
	return Sound_map::load_text(text, game, nullptr, "test");
}

static void test_fallback() {
	Sound_map::clear();
	Sound_map::set_enabled(true);
	// No map at all: identity.
	Sfx_result r = Sound_map::resolve(ctx(Sfx_event::Usecode, 55));
	CHECK(r.sfx == 55 && r.volume_percent == 100 && !r.mapped && !r.silent);
	CHECK(!Sound_map::has_map());
	Sfx_result l;
	CHECK(!Sound_map::find_layer(ctx(Sfx_event::Page_turn, -1), l));
	// Empty file.
	CHECK(load("") == 0);
	CHECK(Sound_map::resolve(ctx(Sfx_event::Usecode, 55)).sfx == 55);
	// A map with rules, none matching.
	CHECK(load("rule event=usecode sfx=10 -> 20\n") == 1);
	r = Sound_map::resolve(ctx(Sfx_event::Usecode, 55));
	CHECK(r.sfx == 55 && !r.mapped);
	r = Sound_map::resolve(ctx(Sfx_event::Egg, 10));
	CHECK(r.sfx == 10 && !r.mapped);
	// Events with no stock sound play only on a match.
	CHECK(!Sound_map::find_layer(ctx(Sfx_event::Page_turn, -1), l));
}

static void test_parse() {
	const char* text =
			"# whole line comment\n"
			"\n"
			"version 1\n"
			"name Test Mod   # trailing\n"
			"game si\n"
			"rule event=usecode sfx=0x37 -> 143   # hex and comment\n"
			"rule event=usecode sfx=1 -> 2 volume=50\r\n"
			"rule event=bogus -> 1\n"
			"rule event=usecode sfx=9\n"
			"nonsense\n"
			"rule event=usecode sfx=3 -> 4\n";
	CHECK(load(text) == 3);
	CHECK(Sound_map::mod_name() == "Test Mod");
	CHECK(Sound_map::resolve(ctx(Sfx_event::Usecode, 55)).sfx == 143);
	Sfx_result r = Sound_map::resolve(ctx(Sfx_event::Usecode, 1));
	CHECK(r.sfx == 2 && r.volume_percent == 50);
	CHECK(Sound_map::resolve(ctx(Sfx_event::Usecode, 3)).sfx == 4);    // loaded after bad lines
	// game line for the other game: ignored.
	CHECK(load("game bg\nrule event=usecode sfx=1 -> 2\n", "si") == 0);
	CHECK(Sound_map::resolve(ctx(Sfx_event::Usecode, 1)).sfx == 1);
	CHECK(load("game bg\nrule event=usecode sfx=1 -> 2\n", "bg") == 1);
	CHECK(load("game any\nrule event=usecode sfx=1 -> 2\n", "si") == 1);
	// none and volume bounds.
	CHECK(load("rule event=usecode sfx=1 -> none\n") == 1);
	r = Sound_map::resolve(ctx(Sfx_event::Usecode, 1));
	CHECK(r.silent && r.mapped);
	CHECK(load("rule event=usecode sfx=1 -> 2 volume=0\nrule event=usecode sfx=1 -> 2 volume=401\n") == 0);
	// tx without ty.
	CHECK(load("rule event=egg tx=5 -> 2\n") == 0);
}

static void test_invalid_target() {
	auto check = [](int n) { return n < 100 || n == 3000; };
	CHECK(Sound_map::load_text("rule event=usecode sfx=1 -> 50\nrule event=usecode sfx=2 -> 150\nrule event=usecode sfx=3 -> 3000\n", "si", check, "test") == 2);
	CHECK(Sound_map::resolve(ctx(Sfx_event::Usecode, 2)).sfx == 2);    // dropped: plays the original
	CHECK(Sound_map::resolve(ctx(Sfx_event::Usecode, 3)).sfx == 3000);
}

static void test_precedence() {
	// fn beats shape.
	load("rule event=usecode shape=5 -> 1\nrule event=usecode fn=0x10 -> 2\n");
	Sfx_ctx c = ctx(Sfx_event::Usecode, 7);
	c.shape   = 5;
	c.fn      = 0x10;
	CHECK(Sound_map::resolve(c).sfx == 2);
	c.fn = 0x11;
	CHECK(Sound_map::resolve(c).sfx == 1);
	// A more specific rule wins whatever its position.
	load("rule event=usecode fn=0x10 -> 2\nrule event=usecode shape=5 -> 1\nrule event=usecode -> 9\n");
	c.fn = 0x10;
	CHECK(Sound_map::resolve(c).sfx == 2);
	// shape+frame beats shape; frame must match.
	load("rule event=usecode shape=5 -> 1\nrule event=usecode shape=5 frame=3 -> 2\n");
	c.fn    = -1;
	c.frame = 3;
	CHECK(Sound_map::resolve(c).sfx == 2);
	c.frame = 4;
	CHECK(Sound_map::resolve(c).sfx == 1);
	c.frame = -1;    // hook did not supply a frame: a rule naming a frame never matches
	CHECK(Sound_map::resolve(c).sfx == 1);
	// tx+ty beats fn.
	load("rule event=egg fn=0x10 -> 1\nrule event=egg tx=7 ty=8 -> 2\n");
	Sfx_ctx e = ctx(Sfx_event::Egg, 4);
	e.fn      = 0x10;
	e.tx      = 7;
	e.ty      = 8;
	CHECK(Sound_map::resolve(e).sfx == 2);
	e.ty = 9;
	CHECK(Sound_map::resolve(e).sfx == 1);
	// weapon+ammo beats weapon; weapon beats wclass.
	load("define wclass polearm 592 603\n"
		 "rule event=hit wclass=polearm -> 1\n"
		 "rule event=hit weapon=592 -> 2\n"
		 "rule event=hit weapon=592 ammo=722 -> 3\n");
	Sfx_ctx h = ctx(Sfx_event::Hit, 80);
	h.weapon  = 603;
	CHECK(Sound_map::resolve(h).sfx == 1);
	h.weapon = 592;
	CHECK(Sound_map::resolve(h).sfx == 2);
	h.ammo = 722;
	CHECK(Sound_map::resolve(h).sfx == 3);
	h.ammo = 5;
	CHECK(Sound_map::resolve(h).sfx == 2);
	// Ties go to the later rule.
	load("rule event=usecode sfx=1 -> 10\nrule event=usecode sfx=1 -> 11\n");
	CHECK(Sound_map::resolve(ctx(Sfx_event::Usecode, 1)).sfx == 11);
	// event=any loses to a named event, and matches other events.
	load("rule event=any sfx=1 -> 10\nrule event=usecode sfx=1 -> 11\n");
	CHECK(Sound_map::resolve(ctx(Sfx_event::Usecode, 1)).sfx == 11);
	CHECK(Sound_map::resolve(ctx(Sfx_event::Script, 1)).sfx == 10);
	// The sfx key alone narrows a rule; a rule without it is the more general one.
	load("rule event=usecode -> 9\nrule event=usecode sfx=1 -> 8\n");
	CHECK(Sound_map::resolve(ctx(Sfx_event::Usecode, 1)).sfx == 8);
	CHECK(Sound_map::resolve(ctx(Sfx_event::Usecode, 2)).sfx == 9);
}

static void test_classes() {
	load("define armour plate 573 576\n"
		 "define surface flesh 478 691\n"
		 "rule event=hit_layer armour=plate -> 1500 volume=60\n"
		 "rule event=hit_layer armour=573 -> 1501\n"
		 "rule event=hit surface=flesh -> 1300\n");
	Sfx_ctx l = ctx(Sfx_event::Hit_layer, -1);
	l.armour  = 576;
	Sfx_result r;
	CHECK(Sound_map::find_layer(l, r) && r.sfx == 1500 && r.volume_percent == 60);
	l.armour = 573;    // a shape number beats the class
	CHECK(Sound_map::find_layer(l, r) && r.sfx == 1501);
	l.armour = 1;
	CHECK(!Sound_map::find_layer(l, r));
	Sfx_ctx h = ctx(Sfx_event::Hit, 80);
	h.target  = 691;
	CHECK(Sound_map::resolve(h).sfx == 1300);
	h.target = 5;
	CHECK(Sound_map::resolve(h).sfx == 80);
	// Unknown class name: warns and drops the rule.
	CHECK(load("rule event=hit wclass=nothing -> 5\n") == 0);
	// Gump kinds and page turn direction.
	load("rule event=gump_open gump=spellbook -> 1010\n"
		 "rule event=page_turn gump=spellbook dir=next -> 1012\n"
		 "rule event=page_turn gump=spellbook -> 1013\n");
	Sfx_ctx g = ctx(Sfx_event::Gump_open, 94);
	g.gump_kind = static_cast<int>(Sfx_gump::Spellbook);
	CHECK(Sound_map::resolve(g).sfx == 1010);
	g.gump_kind = static_cast<int>(Sfx_gump::Container);
	CHECK(Sound_map::resolve(g).sfx == 94);
	Sfx_ctx p = ctx(Sfx_event::Page_turn, -1);
	p.gump_kind = static_cast<int>(Sfx_gump::Spellbook);
	p.dir       = 1;
	CHECK(Sound_map::find_layer(p, r) && r.sfx == 1012);
	p.dir = -1;
	CHECK(Sound_map::find_layer(p, r) && r.sfx == 1013);
}

static void test_original() {
	load("rule event=usecode sfx=55 -> 143\nrule event=usecode sfx=1 -> none\n");
	Sound_map::set_enabled(false);
	// Original: identity, even with matching rules.
	Sfx_result r = Sound_map::resolve(ctx(Sfx_event::Usecode, 55));
	CHECK(r.sfx == 55 && !r.mapped && r.volume_percent == 100);
	r = Sound_map::resolve(ctx(Sfx_event::Usecode, 1));
	CHECK(r.sfx == 1 && !r.silent);
	Sfx_result l;
	CHECK(!Sound_map::find_layer(ctx(Sfx_event::Usecode, 55), l));
	// The setting survives a reload.
	load("rule event=usecode sfx=55 -> 143\n");
	CHECK(!Sound_map::enabled());
	CHECK(Sound_map::resolve(ctx(Sfx_event::Usecode, 55)).sfx == 55);
	Sound_map::set_enabled(true);
	CHECK(Sound_map::resolve(ctx(Sfx_event::Usecode, 55)).sfx == 143);
}

static void test_site() {
	CHECK(load("rule event=engine sfx=43 site=drop_refused -> 20\n"
			   "rule event=engine sfx=43 site=pickup_refused -> 21\n"
			   "rule event=engine sfx=43 -> 22\n"
			   "rule event=engine sfx=43 site=nowhere -> 23\n")
		  == 3);
	Sfx_ctx c = ctx(Sfx_event::Engine, 43);
	CHECK(Sound_map::resolve(c).sfx == 22);    // no site given: the general rule
	c.site = static_cast<int>(Sfx_site::Drop_refused);
	CHECK(Sound_map::resolve(c).sfx == 20);
	c.site = static_cast<int>(Sfx_site::Pickup_refused);
	CHECK(Sound_map::resolve(c).sfx == 21);
	c.site = static_cast<int>(Sfx_site::Schedule);    // a site no rule names: the general rule
	CHECK(Sound_map::resolve(c).sfx == 22);
	// A site rule never matches a hook that does not say where it is.
	CHECK(load("rule event=engine sfx=43 site=schedule -> 20\n") == 1);
	CHECK(Sound_map::resolve(ctx(Sfx_event::Engine, 43)).sfx == 43);
	CHECK(std::string(Sound_map::site_name(Sfx_site::Guard_hammer)) == "guard_hammer");
}

static Sfx_category cat(Sfx_event e, int site = -1) {
	Sfx_ctx c = ctx(e, 1);
	c.site    = site;
	return category_of(c);
}

static void test_category_table() {
	reset_category_percents();
	// Default category of every event, and of Engine sounds by site (card criterion 3).
	CHECK(cat(Sfx_event::Swing) == Sfx_category::Combat);
	CHECK(cat(Sfx_event::Hit) == Sfx_category::Combat);
	CHECK(cat(Sfx_event::Hit_layer) == Sfx_category::Combat);
	CHECK(cat(Sfx_event::Deflect) == Sfx_category::Combat);
	CHECK(cat(Sfx_event::Gump_open) == Sfx_category::Interface);
	CHECK(cat(Sfx_event::Gump_close) == Sfx_category::Interface);
	CHECK(cat(Sfx_event::Page_turn) == Sfx_category::Interface);
	CHECK(cat(Sfx_event::Egg) == Sfx_category::Ambience);
	CHECK(cat(Sfx_event::Usecode) == Sfx_category::World);
	CHECK(cat(Sfx_event::Usecode_item) == Sfx_category::World);
	CHECK(cat(Sfx_event::Script) == Sfx_category::World);
	CHECK(cat(Sfx_event::Shape_sfx) == Sfx_category::World);
	CHECK(cat(Sfx_event::Usecode_call) == Sfx_category::World);
	CHECK(cat(Sfx_event::Usecode_click) == Sfx_category::World);
	CHECK(cat(Sfx_event::Item_say) == Sfx_category::Ambience);
	CHECK(cat(Sfx_event::Engine) == Sfx_category::Ambience);    // no site: ambient engine sound
	CHECK(cat(Sfx_event::Engine, static_cast<int>(Sfx_site::Gump_button)) == Sfx_category::Interface);
	CHECK(cat(Sfx_event::Engine, static_cast<int>(Sfx_site::Drop_map)) == Sfx_category::Interface);
	CHECK(cat(Sfx_event::Engine, static_cast<int>(Sfx_site::Pickup_refused)) == Sfx_category::Interface);
	CHECK(cat(Sfx_event::Engine, static_cast<int>(Sfx_site::Schedule)) == Sfx_category::World);
	CHECK(cat(Sfx_event::Engine, static_cast<int>(Sfx_site::Guard_hammer)) == Sfx_category::World);
	// A hook can name the category (explosion and thunder are magic); out of range falls back to the table.
	Sfx_ctx c  = ctx(Sfx_event::Engine, 1);
	c.category = static_cast<int>(Sfx_category::Magic);
	CHECK(category_of(c) == Sfx_category::Magic);
	c.category = 99;
	CHECK(category_of(c) == Sfx_category::Ambience);
	// Names round trip and unknown names are refused.
	for (int i = 0; i < static_cast<int>(Sfx_category::Count_); i++) {
		CHECK(category_from_name(category_name(static_cast<Sfx_category>(i))) == i);
	}
	CHECK(category_from_name("music") == -1);
	CHECK(category_from_name(nullptr) == -1);
	// Percents: 100 at start, clamped to 0-100, no boost.
	CHECK(category_percent(Sfx_category::Magic) == 100);
	set_category_percent(Sfx_category::Magic, 40);
	CHECK(category_percent(Sfx_category::Magic) == 40);
	CHECK(category_percent(Sfx_category::World) == 100);
	set_category_percent(Sfx_category::Magic, 250);
	CHECK(category_percent(Sfx_category::Magic) == 100);
	set_category_percent(Sfx_category::Magic, -5);
	CHECK(category_percent(Sfx_category::Magic) == 0);
	reset_category_percents();
	CHECK(category_percent(Sfx_category::Magic) == 100);
}

static void test_category_rules() {
	// resolve() reports the table category with no map, and with a map that does not match.
	Sound_map::clear();
	CHECK(Sound_map::resolve(ctx(Sfx_event::Swing, 5)).category == static_cast<int>(Sfx_category::Combat));
	// A rule overrides the category, in either order with volume=.
	CHECK(load("rule event=usecode sfx=1 -> 2 category=magic\n"
			   "rule event=usecode sfx=3 -> 4 volume=50 category=interface\n"
			   "rule event=usecode sfx=5 -> 6 category=interface volume=50\n"
			   "rule event=usecode sfx=7 -> 8\n")
		  == 4);
	Sfx_result r = Sound_map::resolve(ctx(Sfx_event::Usecode, 1));
	CHECK(r.sfx == 2 && r.category == static_cast<int>(Sfx_category::Magic));
	r = Sound_map::resolve(ctx(Sfx_event::Usecode, 3));
	CHECK(r.sfx == 4 && r.volume_percent == 50 && r.category == static_cast<int>(Sfx_category::Interface));
	r = Sound_map::resolve(ctx(Sfx_event::Usecode, 5));
	CHECK(r.sfx == 6 && r.volume_percent == 50 && r.category == static_cast<int>(Sfx_category::Interface));
	r = Sound_map::resolve(ctx(Sfx_event::Usecode, 7));
	CHECK(r.category == static_cast<int>(Sfx_category::World));    // no override: the table
	r = Sound_map::resolve(ctx(Sfx_event::Usecode, 99));
	CHECK(!r.mapped && r.category == static_cast<int>(Sfx_category::World));
	// The rule beats a category the hook set.
	Sfx_ctx c  = ctx(Sfx_event::Usecode, 1);
	c.category = static_cast<int>(Sfx_category::Combat);
	CHECK(Sound_map::resolve(c).category == static_cast<int>(Sfx_category::Magic));
	c.sfx = 99;
	CHECK(Sound_map::resolve(c).category == static_cast<int>(Sfx_category::Combat));
	// A bad category is reported and dropped; the rest of the file loads.
	CHECK(load("rule event=usecode sfx=1 -> 2 category=bogus\n"
			   "rule event=usecode sfx=3 -> 4 category=\n"
			   "rule event=usecode sfx=5 -> 6 category=world\n")
		  == 1);
	CHECK(Sound_map::resolve(ctx(Sfx_event::Usecode, 5)).sfx == 6);
	CHECK(Sound_map::resolve(ctx(Sfx_event::Usecode, 1)).sfx == 1);
	// Original mode still reports the category.
	Sound_map::set_enabled(false);
	CHECK(Sound_map::resolve(ctx(Sfx_event::Swing, 5)).category == static_cast<int>(Sfx_category::Combat));
	Sound_map::set_enabled(true);
}

static Sfx_ctx call(int fn, int shape = -1, int frame = -1) {
	Sfx_ctx c = ctx(Sfx_event::Usecode_call, -1);
	c.fn      = fn;
	c.shape   = shape;
	c.frame   = frame;
	return c;
}

static void test_usecode_call() {
	Sound_map::clear();
	CHECK(!Sound_map::has_call_rules());
	CHECK(load("rule event=usecode sfx=1 -> 2\n") == 1);
	CHECK(!Sound_map::has_call_rules());    // other rules do not turn the hook on
	// fn is required; the bad rule is dropped and the rest loads.
	CHECK(load("rule event=usecode_call shape=810 -> 40\n"
			   "rule event=usecode_call fn=0x889 shape=810 -> 41\n"
			   "rule event=usecode_call fn=0x62C -> 42 category=ambience\n"
			   "rule event=usecode_call fn=0x90D shape=810 frame=2 -> 43\n")
		  == 3);
	CHECK(Sound_map::has_call_rules());
	// Matches fn and caller shape; plays its own target; no sfx needed.
	Sfx_result r = Sound_map::resolve(call(0x889, 810));
	CHECK(r.mapped && !r.silent && r.sfx == 41);
	CHECK(r.category == static_cast<int>(Sfx_category::World));
	// Wrong shape, wrong function, no caller: no match, and nothing to play (sfx stays -1).
	r = Sound_map::resolve(call(0x889, 811));
	CHECK(!r.mapped && r.sfx == -1);
	r = Sound_map::resolve(call(0x88A, 810));
	CHECK(!r.mapped && r.sfx == -1);
	r = Sound_map::resolve(call(0x889));
	CHECK(!r.mapped);
	// A rule without shape matches any caller, with the category override.
	r = Sound_map::resolve(call(0x62C, 5));
	CHECK(r.mapped && r.sfx == 42 && r.category == static_cast<int>(Sfx_category::Ambience));
	r = Sound_map::resolve(call(0x62C));
	CHECK(r.mapped && r.sfx == 42);
	// frame must match when named.
	CHECK(Sound_map::resolve(call(0x90D, 810, 2)).sfx == 43);
	CHECK(!Sound_map::resolve(call(0x90D, 810, 3)).mapped);
	CHECK(!Sound_map::resolve(call(0x90D, 810)).mapped);
	// The usecode_call rule does not fire for a sound event with the same fn.
	Sfx_ctx u = ctx(Sfx_event::Usecode, 7);
	u.fn      = 0x889;
	u.shape   = 810;
	CHECK(!Sound_map::resolve(u).mapped);
	// none silences, and reloading without such rules turns the hook off.
	CHECK(load("rule event=usecode_call fn=1 -> none\n") == 1);
	CHECK(Sound_map::resolve(call(1)).silent);
	CHECK(load("game bg\nrule event=usecode_call fn=1 -> 2\n", "si") == 0);
	CHECK(!Sound_map::has_call_rules());
	Sound_map::clear();
	CHECK(!Sound_map::has_call_rules());
	CHECK(std::string(Sound_map::event_name(Sfx_event::Usecode_call)) == "usecode_call");
}

static Sfx_ctx click(int fn, int target, int shape = 810) {
	Sfx_ctx c = ctx(Sfx_event::Usecode_click, -1);
	c.fn      = fn;
	c.shape   = shape;
	c.target  = target;
	return c;
}

static void test_usecode_click() {
	Sound_map::clear();
	CHECK(!Sound_map::has_click_rules());
	CHECK(load("rule event=usecode_call fn=1 -> 2\n") == 1);
	CHECK(!Sound_map::has_click_rules());    // a usecode_call rule does not turn the click hook on
	// fn is required; the bad rule is dropped and the rest loads.
	CHECK(load("define surface wells 471 617 958\n"
			   "rule event=usecode_click target=802 -> 40\n"
			   "rule event=usecode_click fn=0x889 surface=wells -> 41\n"
			   "rule event=usecode_click fn=0x889 target=741 -> 42\n")
		  == 2);
	CHECK(Sound_map::has_click_rules());
	CHECK(!Sound_map::has_call_rules());
	// The well is chosen: plays. A bag, or no target, does not.
	Sfx_result r = Sound_map::resolve(click(0x889, 471));
	CHECK(r.mapped && !r.silent && r.sfx == 41);
	CHECK(Sound_map::resolve(click(0x889, 617)).sfx == 41);
	CHECK(Sound_map::resolve(click(0x889, 741)).sfx == 42);
	CHECK(!Sound_map::resolve(click(0x889, 802)).mapped);
	CHECK(!Sound_map::resolve(click(0x889, -1)).mapped);
	CHECK(!Sound_map::resolve(click(0x88A, 471)).mapped);
	// The caller (bucket) shape is not needed, and a usecode_call context does not match a click rule.
	CHECK(Sound_map::resolve(click(0x889, 471, 5)).sfx == 41);
	CHECK(!Sound_map::resolve(call(0x889, 810)).mapped);
	CHECK(std::string(Sound_map::event_name(Sfx_event::Usecode_click)) == "usecode_click");
	CHECK(load("game bg\nrule event=usecode_click fn=1 -> 2\n", "si") == 0);
	CHECK(!Sound_map::has_click_rules());
	Sound_map::clear();
	CHECK(!Sound_map::has_click_rules());
}

static Sfx_ctx say(int shape, int fn = -1) {
	Sfx_ctx c = ctx(Sfx_event::Item_say, -1);
	c.shape   = shape;
	c.fn      = fn;
	return c;
}

static void test_item_say() {
	Sound_map::clear();
	CHECK(!Sound_map::has_say_rules());
	CHECK(load("rule event=usecode_call fn=1 -> 2\n") == 1);
	CHECK(!Sound_map::has_say_rules());
	// A list of targets, a gap, and a bad gap (dropped, the rest loads).
	CHECK(load("rule event=item_say shape=496 -> 10,11,12 gap=8\n"
			   "rule event=item_say shape=495 -> 20\n"
			   "rule event=item_say shape=497 -> 30,x\n"
			   "rule event=item_say shape=498 -> 31 gap=0\n"
			   "rule event=item_say shape=499 -> 32 gap=3601\n")
		  == 2);
	CHECK(Sound_map::has_say_rules());
	CHECK(!Sound_map::has_call_rules() && !Sound_map::has_click_rules());
	// No match for other speakers, or for an event with the same shape.
	CHECK(!Sound_map::resolve(say(100)).mapped);
	CHECK(Sound_map::resolve(say(495, 0x1EF)).sfx == 20);
	Sfx_ctx u = ctx(Sfx_event::Usecode, 5);
	u.shape   = 496;
	CHECK(!Sound_map::resolve(u).mapped);
	// A gap blocks the next play, then lets it through; picks come from the list and never repeat in a row.
	Sound_map::set_test_clock(1000);
	int last = -1;
	for (int i = 0; i < 40; i++) {
		Sound_map::set_test_clock(1000 + i * 8000);
		const Sfx_result r = Sound_map::resolve(say(496));
		CHECK(r.mapped && !r.silent && r.sfx >= 10 && r.sfx <= 12 && r.sfx != last);
		last = r.sfx;
		Sound_map::set_test_clock(1000 + i * 8000 + 7999);
		const Sfx_result b = Sound_map::resolve(say(496));
		CHECK(b.mapped && b.silent);    // inside the gap: nothing plays
	}
	// Reload resets the gap.
	Sound_map::set_test_clock(1000 + 39 * 8000 + 100);
	CHECK(Sound_map::resolve(say(496)).silent);
	CHECK(load("rule event=item_say shape=496 -> 10,11 gap=8\n") == 1);
	CHECK(!Sound_map::resolve(say(496)).silent);
	CHECK(std::string(Sound_map::event_name(Sfx_event::Item_say)) == "item_say");
	CHECK(load("game bg\nrule event=item_say shape=1 -> 2\n", "si") == 0);
	CHECK(!Sound_map::has_say_rules());
	Sound_map::set_test_clock(-1);
	Sound_map::clear();
}
int main() {
	test_fallback();
	test_parse();
	test_invalid_target();
	test_precedence();
	test_classes();
	test_original();
	test_site();
	test_category_table();
	test_category_rules();
	test_usecode_call();
	test_usecode_click();
	test_item_say();
	std::cout << passed << " pass, " << failed << " fail" << std::endl;
	return failed == 0 ? 0 : 1;
}
