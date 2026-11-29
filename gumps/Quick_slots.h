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

#ifndef QUICK_SLOTS_H
#define QUICK_SLOTS_H

#include <iosfwd>
#include <map>
#include <string>
#include <vector>

/*
 *  The quick slots of the Tools bar: eight slots per party member, each
 *  holding an item (a shape and frame) or a spell. A slot stores a reference,
 *  never an object, so it survives a save and a load. No SDL and no game
 *  state: the game side is a Quick_world, which the unit test stubs.
 */

constexpr int quick_slot_count = 8;

struct Quick_ref {
	enum Kind {
		empty,
		item,
		spell
	};
	Kind kind  = empty;
	int  shape = 0;     // item
	int  frame = -1;    // item: -1 is any frame
	int  spell_id = 0;    // spell number

	bool operator==(const Quick_ref& o) const {
		return kind == o.kind && shape == o.shape && frame == o.frame && spell_id == o.spell_id;
	}
	bool operator!=(const Quick_ref& o) const {
		return !(*this == o);
	}
};

// One slot as the bar shows it.
struct Slot_view {
	Quick_ref   ref;
	int         count  = 0;        // items left, or casts the carried reagents allow
	bool        usable = false;    // false: drawn greyed out
	std::string reason;            // "", "none left" or "no spellbook"
};

// What the game answers to the slots. npc is the NPC number of the character.
class Quick_world {
public:
	virtual ~Quick_world() = default;
	virtual int  count_items(int npc, int shape, int frame)    = 0;
	// Use the first carried item as a double-click would. True if one was found.
	virtual bool use_item(int npc, int shape, int frame)       = 0;
	virtual bool has_spellbook(int npc)                        = 0;
	virtual int  spell_casts(int npc, int spell)               = 0;
	// Cast through the normal spell path. True if the spell was cast.
	virtual bool cast_spell(int npc, int spell)                = 0;
};

class Quick_slots {
public:
	void      assign(int npc, int slot, const Quick_ref& ref);
	void      clear(int npc, int slot);
	Quick_ref get(int npc, int slot) const;
	bool      any_assigned() const;
	void      clear_all() {
        slots.clear();
	}

	Slot_view              view_slot(int npc, int slot, Quick_world& world) const;
	std::vector<Slot_view> view(int npc, Quick_world& world) const;
	// False if the slot is empty or cannot be used now.
	bool use(int npc, int slot, Quick_world& world) const;

	// <GAMEDAT>/toolbar.dat: versioned text lines. Anything unreadable is ignored.
	void write(std::ostream& out) const;
	void read(std::istream& in);

private:
	std::map<int, std::vector<Quick_ref>> slots;
};

#endif
