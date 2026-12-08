/*
 *  npcextra_core.h - Pure helpers for reading extra NPC records (no game state, no files).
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

#ifndef NPCEXTRA_CORE_H
#define NPCEXTRA_CORE_H

#include <cstddef>
#include <cstdint>
#include <functional>

/*
 *  A save's npc.dat holds one record per NPC, and the engine sizes its NPC
 *  list from the count in the header.  When a mod's initial-game npc.dat
 *  lists more NPCs than a save, the missing records are read from the mod's.
 *  Records have no length field, so to find where record N starts, the
 *  records before it are measured.  These functions only look at bytes.
 */
namespace Npc_extra_core {
	// The "no such position" result of record_pos.
	constexpr size_t npos = static_cast<size_t>(-1);

	// The two counts at the start of an npc.dat.
	struct Counts {
		int type1 = 0;    // NPCs with usecode set by number (incl. the Avatar).
		int type2 = 0;    // The rest.

		int total() const {
			return type1 + type2;
		}
	};

	// Reads the counts.  False if the data is shorter than the header.
	bool read_counts(const uint8_t* data, size_t len, Counts& counts);

	// Tells whether an inventory entry of this shape never has items after
	// it even when its 12-byte entry has a non-zero type field (eggs and
	// virtue stones keep other data there).  May be empty: no such shapes.
	using No_items_fn = std::function<bool(unsigned shape)>;

	// Bytes taken by the record starting at pos, including inventory and
	// scheduled usecode.  0 if the data ends inside it or is malformed.
	size_t record_size(const uint8_t* data, size_t len, size_t pos, const No_items_fn& no_items = No_items_fn());

	// Where record 'index' starts (0 is the Avatar), or npos if the data
	// ends or is malformed before it.
	size_t record_pos(const uint8_t* data, size_t len, int index, const No_items_fn& no_items = No_items_fn());

	// How many records of 'init_total' a save with 'save_total' lacks (0 if
	// it has them all, or either count is not positive).
	int missing_count(int save_total, int init_total);
}    // namespace Npc_extra_core

#endif
