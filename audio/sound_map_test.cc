/*
 *  Tests for Sound_map. No game files, no window.
 *  Build and run:  make audio/sound_map_test && audio/sound_map_test
 */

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
int main() {
	test_fallback();
	test_parse();
	test_invalid_target();
	test_precedence();
	test_classes();
	test_original();
	test_site();
	std::cout << passed << " pass, " << failed << " fail" << std::endl;
	return failed == 0 ? 0 : 1;
}
