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
 *  Unit test for Tools_model (run by make check): the table parser and the
 *  collection of what the party carries. No game is needed.
 */
#ifdef HAVE_CONFIG_H
#	include <config.h>
#endif
#include "Tools_model.h"

#include <cstdio>

static int failures = 0;

#define CHECK(cond)                                                    \
	do {                                                               \
		if (!(cond)) {                                                 \
			std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #cond); \
			++failures;                                                \
		}                                                              \
	} while (0)

static const char* bundled_text = "# test table\n"
								  "tool sextant 650\n"
								  "tool watch 675 21\n"
								  "tool torch 595\n"
								  "readout sextant position\n"
								  "readout watch time\n"
								  "tool-extra 700\n"
								  "currency 644\n"
								  "game 0 2 6\n"
								  "party 4 3 1\n"
								  "party-icon keyring\n";

int main() {
	const Tools_table bundled = parse_tools_table(bundled_text);
	CHECK(bundled.rows.size() == 4);
	CHECK(bundled.rows[0].id == "sextant" && bundled.rows[0].shape == 650 && bundled.rows[0].frame == -1);
	CHECK(bundled.rows[0].readout == "position");
	CHECK(bundled.rows[1].frame == 21 && bundled.rows[1].readout == "time");
	CHECK(bundled.rows[3].extra && bundled.rows[3].shape == 700);
	CHECK(bundled.currency.size() == 1 && bundled.currency[0] == 644);
	CHECK(bundled.game_slots.size() == 3 && bundled.game_slots[1] == 2);
	CHECK(bundled.party_slots.size() == 3 && bundled.party_slots[0] == 4 && bundled.party_icon == "keyring");

	// Empty party: every row present, none carried.
	{
		const auto slots = collect_tools({}, bundled);
		CHECK(slots.size() == 4);
		for (const auto& s : slots) {
			CHECK(!s.carried && s.count == 0 && s.carrier.empty());
		}
	}
	// 200 items, one carrier among several.
	{
		Tools_carrier avatar{"Avatar", {}};
		Tools_carrier dupre{"Dupre", {}};
		for (int i = 0; i < 200; ++i) {
			avatar.items.push_back({1000 + i, 0, 1, nullptr});
		}
		dupre.items.push_back({650, 0, 1, nullptr});
		const auto slots = collect_tools(
				{
						avatar, dupre, Tools_carrier{"Iolo", {}}
        },
				bundled);
		CHECK(slots[0].carried && slots[0].count == 1 && slots[0].carrier == "Dupre");
		CHECK(!slots[1].carried);
	}
	// Three torches across two members; the frame row matches only its frame.
	{
		Tools_carrier a{
				"Avatar", {{595, 0, 2, nullptr}, {675, 11, 1, nullptr}}
        };
		Tools_carrier b{
				"Iolo", {{595, 1, 1, nullptr}, {675, 21, 1, nullptr}}
        };
		const auto slots = collect_tools({a, b}, bundled);
		CHECK(slots[2].count == 3 && slots[2].carrier == "Avatar, Iolo");
		CHECK(slots[1].carried && slots[1].count == 1 && slots[1].carrier == "Iolo" && slots[1].frame == 21);
	}
	// A patch table with rows replaces the bundled one; an empty one does not.
	{
		const Tools_table patch  = parse_tools_table("tool whistle 649 4\n");
		const Tools_table chosen = choose_tools_table(bundled, patch);
		CHECK(chosen.rows.size() == 1 && chosen.rows[0].id == "whistle" && chosen.rows[0].frame == 4);
		CHECK(choose_tools_table(bundled, parse_tools_table("")).rows.size() == 4);
	}
	// A missing table reads as no rows.
	{
		const Tools_table none = parse_tools_table("");
		CHECK(none.rows.empty());
		CHECK(collect_tools(
					  {
							  Tools_carrier{"Avatar", {{650, 0, 1, nullptr}}}
        },
					  none)
					  .empty());
	}
	// Malformed rows are ignored, the good ones around them are kept.
	{
		const Tools_table t = parse_tools_table("tool\n"
												"tool bad notanumber\n"
												"tool neg -3\n"
												"tool big 70000\n"
												"readout x sideways\n"
												"widget x 1\n"
												"tool ok 12 3 4\n"
												"tool good 0x20 *\n");
		CHECK(t.rows.size() == 1);
		CHECK(t.rows[0].id == "good" && t.rows[0].shape == 32 && t.rows[0].frame == -1);
	}
	if (failures == 0) {
		std::printf("tools_model_test: PASS\n");
	}
	return failures == 0 ? 0 : 1;
}
