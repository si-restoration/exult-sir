/*
 *  npcextra.h - Extra NPC records for saves made before a mod added NPCs.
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

#ifndef NPCEXTRA_H
#define NPCEXTRA_H

#include <cstddef>
#include <cstdint>
#include <vector>

/*
 *  The NPC list is sized from the save's npc.dat.  When the game's patch
 *  folder has an initgame.dat (a mod's initial game) that lists more NPCs,
 *  the records the save lacks are read from it, so NPCs a mod added after the
 *  save was made exist in the old save.  They start as in a new game and are
 *  written to npc.dat with the rest on the next save, so this happens once.
 *  With no such file, or no missing NPCs, nothing here changes anything.
 */
struct Npc_extra_data {
	std::vector<uint8_t> npc;          // The mod's npc.dat.
	std::vector<uint8_t> schedule;     // The mod's schedule.dat.
	int                  first = 0;    // First NPC number the save lacks.
	int                  total = 0;    // NPCs in the mod's initial game.
	size_t               pos   = 0;    // Where record 'first' starts in 'npc'.
};

// Loads the mod's records if it lists more than save_total NPCs.
// False (and 'extra' untouched) when there is nothing to add.
bool Npc_extra_load(int save_total, Npc_extra_data& extra);

#endif
