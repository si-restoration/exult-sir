/*
 *  npc_slot.h - Pure helper: is an NPC slot really free?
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

#ifndef NPC_SLOT_H
#define NPC_SLOT_H

#include <cstddef>
#include <string>

/*
 *  The engine flags a slot "unused" when its record has no iflag2 bit, but retail and mod data can
 *  still give such a slot a name or a schedule (the 240-255 placeholders, for example).
 *  A slot is free only if it is flagged unused and has no schedule entries and no real name.
 */
inline bool Npc_slot_is_free(const std::string& name, std::size_t schedule_count, bool unused) {
	if (!unused || schedule_count != 0) {
		return false;
	}
	return name.empty() || name == "Reserved";
}

#endif
