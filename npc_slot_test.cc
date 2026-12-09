/*
 *  npc_slot_test.cc - Unit tests for Npc_slot_is_free.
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

#ifdef HAVE_CONFIG_H
#	include <config.h>
#endif

#include "npc_slot.h"

#include <cstdlib>
#include <iostream>

static int failures = 0;

#define CHECK(cond)                                                                       \
	do {                                                                                  \
		if (!(cond)) {                                                                    \
			std::cerr << __FILE__ << ':' << __LINE__ << ": CHECK failed: " #cond << '\n'; \
			++failures;                                                                   \
		}                                                                                 \
	} while (0)

int main() {
	// Genuinely empty slots stay free.
	CHECK(Npc_slot_is_free("", 0, true));
	CHECK(Npc_slot_is_free("Reserved", 0, true));
	// A retail placeholder with a name (Owings 239) or a schedule is not free.
	CHECK(!Npc_slot_is_free("Owings", 0, true));
	CHECK(!Npc_slot_is_free("", 3, true));
	CHECK(!Npc_slot_is_free("Malloy", 8, true));
	CHECK(!Npc_slot_is_free("Reserved", 1, true));
	// A slot the engine does not flag unused is never free.
	CHECK(!Npc_slot_is_free("", 0, false));
	CHECK(!Npc_slot_is_free("Reserved", 0, false));
	if (failures) {
		std::cerr << failures << " failure(s)\n";
		return EXIT_FAILURE;
	}
	std::cout << "npc_slot_test: all checks passed\n";
	return EXIT_SUCCESS;
}
