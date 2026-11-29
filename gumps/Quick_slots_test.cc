/*
Copyright (C) 2026 The Exult Team

This program is free software; you can redistribute it and/or
modify it under the terms of the GNU General Public License
as published by the Free Software Foundation; either version 2
of the License, or (at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with this program; if not, write to the Free Software
Foundation, Inc., 59 Temple Place - Suite 330, Boston, MA  02111-1307, USA.
*/

/*
 *  Unit test for Quick_slots (run by make check): assignment, per-character
 *  storage, the save file and use through a stubbed world.
 */
#ifdef HAVE_CONFIG_H
#	include <config.h>
#endif
#include "Quick_slots.h"

#include <cstdio>
#include <sstream>

static int failures = 0;

#define CHECK(cond)                                                    \
	do {                                                               \
		if (!(cond)) {                                                 \
			std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #cond); \
			++failures;                                                \
		}                                                              \
	} while (0)

namespace {
	struct Stub : Quick_world {
		int  items       = 3;
		bool book        = true;
		int  casts       = 2;
		int  used        = 0;
		int  cast        = 0;
		int  last_npc    = -1;

		int count_items(int, int, int) override {
			return items;
		}
		bool use_item(int npc, int, int) override {
			last_npc = npc;
			++used;
			return true;
		}
		bool has_spellbook(int) override {
			return book;
		}
		int spell_casts(int, int) override {
			return casts;
		}
		bool cast_spell(int npc, int) override {
			last_npc = npc;
			++cast;
			return true;
		}
	};

	Quick_ref potion() {
		Quick_ref r;
		r.kind  = Quick_ref::item;
		r.shape = 340;
		r.frame = 2;
		return r;
	}

	Quick_ref spell(int n) {
		Quick_ref r;
		r.kind  = Quick_ref::spell;
		r.spell_id = n;
		return r;
	}
}    // namespace

int main() {
	Stub        world;
	Quick_slots q;
	CHECK(!q.any_assigned());
	CHECK(q.get(0, 0).kind == Quick_ref::empty);

	// assign, get, clear, and the slot range
	q.assign(0, 1, potion());
	CHECK(q.get(0, 1) == potion());
	CHECK(q.any_assigned());
	q.assign(0, 8, potion());
	q.assign(0, -1, potion());
	CHECK(q.get(0, 8).kind == Quick_ref::empty);
	q.clear(0, 1);
	CHECK(q.get(0, 1).kind == Quick_ref::empty && !q.any_assigned());

	// per-character isolation
	q.assign(0, 0, potion());
	q.assign(7, 0, spell(12));
	CHECK(q.get(0, 0) == potion() && q.get(7, 0) == spell(12) && q.get(3, 0).kind == Quick_ref::empty);

	// save then load round trip
	{
		std::stringstream s;
		q.write(s);
		Quick_slots r;
		r.read(s);
		CHECK(r.get(0, 0) == potion() && r.get(7, 0) == spell(12) && r.get(7, 1).kind == Quick_ref::empty);
	}
	// garbage, an empty file and a newer version load as no slots
	{
		Quick_slots r;
		r.assign(0, 0, potion());
		std::istringstream garbage("\x01\x02 nonsense\nslot x y z\n");
		r.read(garbage);
		CHECK(!r.any_assigned());
		std::istringstream newer("version 2\nslot 0 0 item 340 2\n");
		r.read(newer);
		CHECK(!r.any_assigned());
		std::istringstream empty("");
		r.read(empty);
		CHECK(!r.any_assigned());
		std::istringstream partly("version 1\nslot 0 0 item 340 2\nslot 0 99 item 1 1\nslot 0 1 spell -4\nbogus\n");
		r.read(partly);
		CHECK(r.get(0, 0) == potion() && r.get(0, 1).kind == Quick_ref::empty);
	}

	// an item slot: the stub is called once, for the slot's character
	CHECK(q.use(0, 0, world) && world.used == 1 && world.last_npc == 0);
	// no item left: greyed out and not used
	world.items = 0;
	{
		const Slot_view v = q.view_slot(0, 0, world);
		CHECK(!v.usable && v.reason == "none left");
		CHECK(!q.use(0, 0, world) && world.used == 1);
	}
	// an empty slot cannot be used
	CHECK(!q.use(0, 5, world));
	// a spell slot without a book is unusable; with one it casts and shows the reagent count
	world.book = false;
	{
		const Slot_view v = q.view_slot(7, 0, world);
		CHECK(!v.usable && v.reason == "no spellbook");
		CHECK(!q.use(7, 0, world) && world.cast == 0);
	}
	world.book = true;
	{
		const Slot_view v = q.view_slot(7, 0, world);
		CHECK(v.usable && v.count == 2);
		CHECK(q.use(7, 0, world) && world.cast == 1 && world.last_npc == 7);
	}
	CHECK(q.view(7, world).size() == static_cast<size_t>(quick_slot_count));

	if (failures == 0) {
		std::printf("quick_slots_test: PASS\n");
	}
	return failures == 0 ? 0 : 1;
}
