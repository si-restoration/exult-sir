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
Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA  02110-1301, USA.
*/

#ifndef INV_TEST_H
#define INV_TEST_H

#include <string>

class Gump;

/*
 *  Party inventory commands for the menu test driver (Mui_selftest): item
 *  categories (inv-expect-category, inv-check-all-classes, inv-set-patch,
 *  inv-list) and the model (inv-party, inv-new, inv-do, inv-expect-*). Only
 *  reached while EXULT_MUI_TEST runs a script.
 */
namespace Inv_test {
	// Run cmd if it is an inventory command; false if it is not one.
	bool run(const std::string& cmd, const std::string& rest);
	// The gump a script names: inventory (the party inventory), npc:N or
	// bag:LABEL (the open gump of that member or bag); nullptr if none.
	Gump* gump_of(const std::string& spec);
}    // namespace Inv_test

#endif
