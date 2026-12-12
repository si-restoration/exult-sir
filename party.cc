/**
 ** Party.cc - Manage the party.
 **
 ** Written: 4/8/02 - JSF
 **
 ** Portions adapted from XCAST3D (Quest of the Companions), GPL-2.0 or later,
 ** github.com/xcast3d/exult-co-op-mode (standalone/formation, 552e30f98).
 **/
/*  Copyright (C) 2002-2022  The Exult Team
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

#include "party.h"

#include "Configuration.h"
#include "Face_stats.h"
#include "Gump_manager.h"
#include "ShortcutBar_gump.h"
#include "actors.h"
#include "chunks.h"
#include "dir.h"
#include "effects.h"
#include "exult.h"
#include "frameseq.h"
#include "gamemap.h"
#include "gamewin.h"
#include "ignore_unused_variable_warning.h"
#include "items.h"
#include "party_formation_core.h"
#include "paths.h"
#include "schedule.h"
#include "ucmachine.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <map>
#include <string>
#include <vector>

using std::cout;
using std::endl;

/*
 *  Create.
 */

Party_manager::Party_manager() : party{}, party_count(0), dead_party{}, dead_party_count(0), valid{}, validcnt(0) {}

/*
 *  Add NPC to party.
 *
 *  Output: false if no room or already a member.
 */

bool Party_manager::add_to_party(Actor* npc    // (Should not be the Avatar.)
) {
	const size_t maxparty = party.size();
	if (!npc || party_count == maxparty || npc->is_in_party()) {
		return false;
	}
	remove_from_dead_party(npc);    // Just to be sure.
	npc->set_alignment(Actor::good);
	npc->set_party_id(party_count);
	npc->set_flag(Obj_flags::in_party);
	// We can take items.
	npc->set_flag_recursively(Obj_flags::okay_to_take);
	party[party_count++] = npc->get_npc_num();
	if (g_shortcutBar) {
		g_shortcutBar->set_changed();
	}
	Face_stats::UpdateButtons();
	return true;
}

/*
 *  change the party's order.
 */

bool Party_manager::move_member(int from, int to) {
	const int count = static_cast<int>(party_count);
	if (from < 0 || to < 0 || from >= count || to >= count || from == to) {
		return false;
	}
	const int num = party[from];
	if (from < to) {
		for (int i = from; i < to; ++i) {
			party[i] = party[i + 1];
		}
	} else {
		for (int i = from; i > to; --i) {
			party[i] = party[i - 1];
		}
	}
	party[to] = num;
	for (int i = std::min(from, to); i <= std::max(from, to); ++i) {
		if (Actor* npc = gwin->get_npc(party[i])) {
			npc->set_party_id(i);
		}
	}
	if (g_shortcutBar) {
		g_shortcutBar->set_changed();
	}
	Face_stats::UpdateButtons();
	return true;
}

/*
 *  Remove party member.
 *
 *  Output: false if not found.
 */

bool Party_manager::remove_from_party(Actor* npc) {
	if (!npc) {
		return false;
	}
	const int id = npc->get_party_id();
	if (id == -1) {    // Not in party?
		return false;
	}
	const int npc_num = npc->get_npc_num();
	if (party[id] != npc_num) {
		cout << "Party mismatch!!" << endl;
		return false;
	}
	// Shift the rest down.
	for (size_t i = id + 1; i < party_count; i++) {
		Actor* npc2 = gwin->get_npc(party[i]);
		if (npc2) {
			npc2->set_party_id(i - 1);
		}
		party[i - 1] = party[i];
	}
	npc->clear_flag(Obj_flags::in_party);
	party_count--;
	party[party_count] = 0;
	npc->set_party_id(-1);
	Party_member_left(npc);
	if (g_shortcutBar) {
		g_shortcutBar->set_changed();
	}
	Face_stats::UpdateButtons();
	return true;
}

/*
 *  Find index of NPC in dead party list.
 *
 *  Output: Index, or -1 if not found.
 */

int Party_manager::in_dead_party(Actor* npc) const {
	const int num = npc->get_npc_num();
	for (size_t i = 0; i < dead_party_count; i++) {
		if (dead_party[i] == num) {
			return i;
		}
	}
	return -1;
}

/*
 *  Add NPC to dead party list.
 *
 *  Output: false if no room or already a member.
 */

bool Party_manager::add_to_dead_party(Actor* npc    // (Should not be the Avatar.)
) {
	const size_t maxparty = dead_party.size();
	if (!npc || dead_party_count == maxparty || in_dead_party(npc) >= 0) {
		return false;
	}
	dead_party[dead_party_count++] = npc->get_npc_num();
	return true;
}

/*
 *  Remove NPC from dead party list.
 *
 *  Output: false if not found.
 */

bool Party_manager::remove_from_dead_party(Actor* npc) {
	if (!npc) {
		return false;
	}
	const int id = in_dead_party(npc);    // Get index.
	if (id == -1) {                       // Not in list?
		return false;
	}
	// Shift the rest down.
	for (size_t i = id + 1; i < dead_party_count; i++) {
		dead_party[i - 1] = dead_party[i];
	}
	dead_party_count--;
	dead_party[dead_party_count] = 0;
	return true;
}

/*
 *  Update party status of an NPC that has died or been resurrected.
 */

void Party_manager::update_party_status(Actor* npc) {
	if (npc->is_dead()) {    // Dead?
		// Move party members to dead list.
		if (remove_from_party(npc)) {
			add_to_dead_party(npc);
		}
	} else {    // Alive.
		if (remove_from_dead_party(npc)) {
			add_to_party(npc);
		}
	}
}

/*
 *  In case NPC's were read after usecode, set party members' id's, and
 *  move dead members into separate list.
 */

void Party_manager::link_party() {
	// avatar is a party member too
	gwin->get_main_actor()->set_flag(Obj_flags::in_party);
	// You own your own stuff.
	gwin->get_main_actor()->set_flag_recursively(Obj_flags::okay_to_take);
	const size_t tmp_party_count = party_count;
	party_count = dead_party_count = 0;
	// Now process them.
	for (size_t i = 0; i < tmp_party_count; i++) {
		if (party[i] <= 0) {    // Fix corruption.
			continue;
		}
		Actor* npc = gwin->get_npc(party[i]);
		// Shouldn't happen!
		if (!npc) {
			continue;    // Skip bad entry.
		}
		int oldid = npc->get_party_id();
		// But this has happened:
		if (oldid >= 0 && static_cast<unsigned int>(oldid) < party_count) {
			continue;    // Skip bad entry.
		}
		const int npc_num = npc->get_npc_num();
		if (npc->is_dead()) {    // Put dead in special list.
			npc->set_party_id(-1);
			if (dead_party_count >= dead_party.size()) {
				continue;
			}
			dead_party[dead_party_count++] = npc_num;
			continue;
		}
		npc->set_party_id(party_count);
		party[party_count++] = npc_num;
		// ++++This messes up places where they should wait, and should be
		// unnecessary.
		//		npc->set_schedule_type(Schedule::follow_avatar);
		// We can use all his/her items.
		npc->set_flag_recursively(Obj_flags::okay_to_take);
		npc->set_flag(Obj_flags::in_party);
	}
}

/*
 *  Stock Exult's walking in formation, as it was: used unless the original
 *  walk is on (Party_original_walk).
 */
/*
 *  For each party member, this array has the party ID's (or -1) of the
 *  two member's followers, arrayed as follows:
 *          A
 *             0 1
 *            2 3 4
 *           7 5 6 8
 */
static const int followers[EXULT_PARTY_MAX + 1][2] = {
		{ 0,  1}, // These follow Avatar (ID = -1).
		{ 2,  3}, // Follow 0.
		{-1,  4}, // Follow 1.
		{ 7, -1}, // Follow 2.
		{ 5,  6}, // Follow 3.
		{-1,  8}, // Follow 4.
		{-1, -1},
        {-1, -1},
        {-1, -1}
};

/*
 *  Offsets for the follower, depending on direction (0-3, with
 *  0 = North, 1 = East, 2 = South, 3 = West).
 */
static const int left_offsets[4][2] = {
		// Follower is behind and to left.
		{-2,  2}, // North.
		{-2, -2}, // East.
		{ 2, -2}, // South.
		{ 2,  2}
};     // West.
static const int right_offsets[4][2] = {
		// Follower is behind and to right.
		{ 2,  2}, // North.
		{-2,  2}, // East.
		{-2, -2}, // South.
		{ 2, -2}
};    // West.

/*
 *  This should be called each time the Avatar takes a step while under
 *  control of the user.
 */

void Party_manager::get_followers_stock(int dir    // Direction (0-7) Avatar just stepped.
) {
	validcnt = 0;    // Get party members to control.
	for (size_t i = 0; i < party_count; i++) {
		Actor* npc = gwin->get_npc(party[i]);
		if (!npc || npc->get_flag(Obj_flags::asleep) || npc->get_flag(Obj_flags::paralyzed) || npc->is_dead()) {
			continue;    // Not available.
		}
		const int sched = npc->get_schedule_type();
		// Skip if in combat or set to 'wait'.
		if (sched != Schedule::combat && sched != Schedule::wait &&
			// Loiter added for SI.
			sched != Schedule::loiter && !npc->in_queue()) {    // Already walking?
			valid[validcnt++] = npc;
		}
	}
	if (validcnt) {
		// Followers glide in time with the leader's step.
		Actor* leader = gwin->get_main_actor();
		uint32 start;
		int    ms;
		Actor::follow_glide_ms = leader && leader->get_glide_timing(start, ms) ? ms : 0;
		move_followers_stock(leader, -1, dir);
		Actor::follow_glide_ms = 0;
	}
}

/*
 *  To walk in formation, each party member will have one or two other
 *  party members who will follow him on each step.
 */

void Party_manager::move_followers_stock(
		Actor* npc,       // Party member who just stepped.
		int    vindex,    // Index within 'valid'.
		int    dir        // Direction (0-7) he stepped in.
) const {
	ignore_unused_variable_warning(vindex);
	const int        id   = npc->get_party_id();    // (-1 if Avatar).
	const Tile_coord pos  = npc->get_tile();
	const int        lnum = followers[1 + id][0];
	const int        rnum = followers[1 + id][1];
	if (lnum == -1 && rnum == -1) {
		return;    // Nothing to do.
	}
	const int dir4 = dir / 2;    // 0-3 now.
	Actor*    lnpc = (lnum == -1 || static_cast<unsigned>(lnum) >= validcnt) ? nullptr : valid[lnum];
	Actor*    rnpc = (rnum == -1 || static_cast<unsigned>(rnum) >= validcnt) ? nullptr : valid[rnum];
	int       ldir = -1;
	int       rdir = -1;
	// Have each take a step.
	if (lnpc) {
		ldir = step_stock(lnpc, npc, dir, pos + Tile_coord(left_offsets[dir4][0], left_offsets[dir4][1], 0));
	}
	if (rnpc) {
		rdir = step_stock(rnpc, npc, dir, pos + Tile_coord(right_offsets[dir4][0], right_offsets[dir4][1], 0));
	}
	if (ldir >= 0 && !lnpc->is_dead()) {
		move_followers_stock(lnpc, lnum, ldir);
	}
	if (rdir >= 0 && !rnpc->is_dead()) {
		move_followers_stock(rnpc, rnum, rdir);
	}
}

// EXULT_PARTY_LOG=<file>: why the party walks as it does, step by step.
static std::FILE* Party_log() {
	static std::FILE* log = [] {
		const char* name = std::getenv("EXULT_PARTY_LOG");
		return name ? std::fopen(name, "w") : nullptr;
	}();
	return log;
}

/*
 *  The Edition's options: both off unless the config says yes.
 */
namespace {
	bool walk_flag     = false;
	bool commands_flag = false;

	// Texts (exultmsg.txt, registry block 28).
	struct Strings {
		static auto HoldHere() {
			return get_text_msg(0x1346 - msg_file_start);
		}

		static auto JourneyOnward() {
			return get_text_msg(0x1347 - msg_file_start);
		}

		static auto Locked() {
			return get_text_msg(0x1348 - msg_file_start);
		}

		static auto IdleLine(int i) {
			return get_text_msg(0x1349 + i - msg_file_start);
		}

		static auto OrderChoose() {
			return get_text_msg(0x134F - msg_file_start);
		}

		static auto OrderHeld() {
			return get_text_msg(0x1350 - msg_file_start);
		}

		static auto FacesHidden() {
			return get_text_msg(0x1351 - msg_file_start);
		}
	};
}    // namespace

// Stops a hold and an order in progress (the commands option went off).
static void Party_commands_off();

bool Party_original_walk() {
	return walk_flag && Game_window::get_instance()->walk_in_formation;
}

bool Party_walk_setting() {
	return walk_flag;
}

bool Party_commands_on() {
	return commands_flag;
}

void Party_formation_refresh_config() {
	std::string str;
	config->value("config/gameplay/party_formation/walk", str, "no");
	walk_flag = str == "yes";
	config->set("config/gameplay/party_formation/walk", walk_flag ? "yes" : "no", false);
	config->value("config/gameplay/party_formation/commands", str, "no");
	commands_flag = str == "yes";
	config->set("config/gameplay/party_formation/commands", commands_flag ? "yes" : "no", false);
	if (!commands_flag) {
		Party_commands_off();
	}
}

/*
 *  The formation's spots and offsets are in party_formation_core.cc.
 */
namespace {
	// Straight steps the new way before the formation turns.
	constexpr int formation_turn_steps = 2;

	// A follower's spot, as tiles from the leader.
	Tile_coord Spot_offset(int count, int k, int face, bool mirror) {
		const Formation_xy xy = Formation_offset(Formation_spot_at(count, k), face, mirror);
		return Tile_coord(xy.x, xy.y, 0);
	}
}    // namespace

/*
 *  This should be called each time the Avatar takes a step while under
 *  control of the user.
 */

void Party_manager::get_followers(int dir    // Direction (0-7) Avatar just stepped.
) {
	if (!Party_original_walk()) {
		get_followers_stock(dir);
		return;
	}
	Actor* leader = gwin->get_main_actor();
	validcnt      = 0;    // Get party members to control.
	for (size_t i = 0; i < party_count; i++) {
		Actor* npc = gwin->get_npc(party[i]);
		// (2026-12-12) knocked out (no health left) too, as Actor::follow has it:
		// one was stepped along the ground with the party, then left for good
		// once a walk was queued for it, which it can't take.
		if (!npc || !npc->can_act()) {
			continue;    // Not available.
		}
		const int sched = npc->get_schedule_type();
		// Skip if in combat or set to 'wait'.  (2026-11-25) One walking a path back to the party (catching up to its spot,
		// see move_followers) keeps its place in the formation; it just
		// isn't stepped.
		if (sched != Schedule::combat && sched != Schedule::wait &&
			// Loiter added for SI.
			sched != Schedule::loiter && (!npc->in_queue() || sched == Schedule::follow_avatar)) {    // Already walking?
			valid[validcnt++] = npc;
		}
	}
	// after a sharp turn (90 degrees or more), for a few steps
	// followers don't trade places with one another (see step).
	// Which way it went, from where it was (the direction given is one of
	// four: walking a diagonal, east and north by turns, looked like a turn
	// every step, so they never traded places and one in the way stuck).
	const Tile_coord lpos     = leader ? leader->get_tile() : Tile_coord(-1, -1, -1);
	int              move_dir = dir;
	if (last_lead_pos.tx >= 0 && lpos != last_lead_pos && last_lead_pos.distance_2d(lpos) <= 2) {
		move_dir = Get_direction(last_lead_pos.ty - lpos.ty, lpos.tx - last_lead_pos.tx);
	}
	last_lead_pos = lpos;
	if (last_dir >= 0) {
		const int diff = (move_dir - last_dir + 8) % 8;
		if (std::min(diff, 8 - diff) >= 2) {
			turn_steps_left = 4;
		} else if (turn_steps_left > 0) {
			--turn_steps_left;
		}
	}
	last_dir = move_dir;
	// (2026-11-25) the formation faces one of four ways, as in
	// the original.  A straight step turns it that way; a diagonal one
	// keeps the way it faces when that is one of the diagonal's two (going
	// northeast facing north, it slides along), else the way the leader
	// faces.
	int        face     = formation_face;
	const bool diagonal = move_dir % 2 != 0;
	const int  vert     = (move_dir == 1 || move_dir == 7) ? 0 : 2;    // A diagonal's two ways.
	const int  horiz    = (move_dir == 1 || move_dir == 3) ? 1 : 3;
	if (!diagonal) {
		face = move_dir / 2;
	} else if (face != vert && face != horiz) {
		face = (dir / 2) % 4;
	}
	// (2026-11-25) a little grace before it turns.  The
	// formation turns only after a few steps the new way: with WASD a key
	// tapped on the way into a diagonal (east, then north and east) was a
	// straight step, and the party swung round for it.  A diagonal step
	// leaning the new way neither counts nor cancels it; a step any other
	// way does.
	if (formation_face >= 0 && face != formation_face) {
		if (face == pending_face) {
			++pending_steps;
		} else {
			pending_face  = face;
			pending_steps = 1;
		}
		if (pending_steps < formation_turn_steps) {
			face = formation_face;
		}
	} else if (pending_face >= 0 && !(diagonal && (pending_face == vert || pending_face == horiz))) {
		pending_face  = -1;
		pending_steps = 0;
	}
	if (face != formation_face) {
		pending_face  = -1;
		pending_steps = 0;
		// Turning: the formation or its mirror image, whichever is nearer
		// where everyone is.
		if (formation_face >= 0 && leader) {
			turn_steps_left = 4;
			choose_mirror(leader, face);
		}
		formation_face = face;
	}
	lead      = leader;
	lead_dir  = move_dir;
	lead_face = dir;
	if (validcnt) {
		// Followers glide in time with the leader's step (smooth walking).
		uint32 start;
		int    ms;
		Actor::follow_glide_ms = leader && leader->get_glide_timing(start, ms) ? ms : 0;
		move_followers(leader, -1, dir);
		Actor::follow_glide_ms = 0;
	}
	lead = nullptr;
}

/*
 *  the followers walking in formation, in its order (nearest
 *  the leader first), eight at most.
 */

std::vector<Actor*> Party_manager::formation_members(const Actor* leader) const {
	std::vector<Actor*> line;
	for (size_t i = 0; i < validcnt; ++i) {
		if (valid[i] != leader && !valid[i]->is_dead()) {
			line.push_back(valid[i]);
		}
	}
	std::stable_sort(line.begin(), line.end(), [this](const Actor* a, const Actor* b) {
		return formation_slot(a) < formation_slot(b);
	});
	if (line.size() > static_cast<size_t>(formation_max)) {
		line.resize(formation_max);
	}
	return line;
}

/*
 *  (2026-11-22) on a turn, the formation or its mirror image,
 *  whichever is nearer where everyone is.  Turning around, the spots to
 *  the left and right change sides, and everyone swung across to keep
 *  theirs (one at the formation's south corner going east went to its
 *  north corner going west); mirrored, each turns about and keeps to its
 *  side, in the same row.
 */

void Party_manager::choose_mirror(Actor* leader, int face) const {
	const std::vector<Actor*> line = formation_members(leader);
	if (line.empty()) {
		return;
	}
	const int        count = static_cast<int>(line.size());
	const Tile_coord lpos  = leader->get_tile();
	// Where each follower is, as tiles from the leader.
	Formation_xy at[formation_max];
	for (int k = 0; k < count; ++k) {
		const Tile_coord t = line[k]->get_tile();
		at[k]              = {Tile_coord::delta(lpos.tx, t.tx), Tile_coord::delta(lpos.ty, t.ty)};
	}
	auto cost = [&](bool mirror) {
		return Formation_mirror_cost(count, face, mirror, at);
	};
	if (cost(!mirrored) < cost(mirrored)) {
		mirrored = !mirrored;
	}
}

int Party_manager::formation_slot(const Actor* npc) const {
	return npc->get_party_id();
}

/*
 *  (2026-11-25) each follower steps toward its own spot in
 *  the formation, measured from the leader, front rows first.  (Exult's
 *  tree had each follow another member, looked up by party number in a
 *  list that leaves out the busy: one could be stepped twice toward two
 *  spots, back and forth, and another never, left behind.)
 */

/*
 *  (2026-11-29) a formation spot inside a building, walking
 *  past it outside, sent its follower round through the door to it and
 *  back out.  Walking a straight line from the leader to the spot, the last
 *  tile before something in the way is used instead; party members on the
 *  line don't count.  Unchanged when the line is clear, or blocked at once.
 *  Every spot, so the formation squeezes in near walls and trees.
 */
static bool Party_member_at(const Tile_coord& t) {
	Game_window*   gwin = Game_window::get_instance();
	Party_manager* pman = gwin->get_party_man();
	for (int i = -1; i < pman->get_count(); ++i) {
		Actor* each = i < 0 ? gwin->get_main_actor() : gwin->get_npc(pman->get_member(i));
		if (each && each->blocks(Tile_coord(t.tx, t.ty, each->get_lift()))) {
			return true;
		}
	}
	return false;
}

// Under a roof (inside a building)?
bool Under_roof(const Tile_coord& t) {
	Map_chunk* chunk = Game_window::get_instance()->get_map()->get_chunk_safely(t.tx / c_tiles_per_chunk, t.ty / c_tiles_per_chunk);
	return chunk && chunk->is_roof(t.tx % c_tiles_per_chunk, t.ty % c_tiles_per_chunk, t.tz) != 255;
}

static Tile_coord Spot_on_leaders_side(Actor* npc, const Actor* leader, const Tile_coord& spot) {
	// (2026-11-30: for anything in the way, indoors too, not only a house
	// with the leader outside: walking a house's inside walls, a follower
	// went out; the party squeezes in, as along swamps, rather than one
	// going round.)
	Tile_coord from  = leader->get_tile();
	Tile_coord clear = from;    // The last tile one could stand on.
	bool       moved = false;
	const int  steps = from.distance_2d(spot);
	for (int i = 0; i < steps; ++i) {
		Tile_coord next = from.get_neighbor(Get_direction(from.ty - spot.ty, spot.tx - from.tx));
		if (npc->is_blocked(next, &from)) {
			if (!Party_member_at(next)) {
				return moved ? clear : spot;    // A wall: the tile before it.
			}
			next.tz = from.tz;    // Someone of the party: go on past.
		} else {
			clear = next;
			moved = true;
		}
		from = next;
	}
	return spot;
}

// Is the straight line from 'from' to 'to' open for 'npc' (party members
// on it don't count)?
static bool Straight_way(Actor* npc, Tile_coord from, const Tile_coord& to) {
	const int steps = from.distance_2d(to);
	for (int i = 0; i < steps; ++i) {
		Tile_coord next = from.get_neighbor(Get_direction(from.ty - to.ty, to.tx - from.tx));
		if (npc->is_blocked(next, &from) && !Party_member_at(next)) {
			return false;
		}
		from = next;
	}
	return true;
}

void Party_manager::move_followers(
		Actor* npc,       // The leader, who just stepped.
		int    vindex,    // (Unused.)
		int    dir        // Direction (0-7) it stepped in.
) const {
	ignore_unused_variable_warning(vindex);
	if (single_file(npc, dir)) {
		return;
	}
	const std::vector<Actor*> line = formation_members(npc);
	if (line.empty()) {
		return;
	}
	const int        count = static_cast<int>(line.size());
	const int        face  = formation_face >= 0 ? formation_face : (dir / 2) % 4;
	const Tile_coord pos   = npc->get_tile();
	if (std::FILE* log = Party_log()) {
		std::fprintf(
				log, "%d,%d facing %d%s (waiting %d/%d) going %d\n", pos.tx, pos.ty, face, mirrored ? " mirrored" : "",
				pending_face, pending_steps, lead_dir);
		std::fflush(log);
	}
	// The leader's step, to aim ahead of a spot that moves with it.
	const Tile_coord next    = pos.get_neighbor(lead_dir);
	const int        ahead_x = Tile_coord::delta(pos.tx, next.tx);
	const int        ahead_y = Tile_coord::delta(pos.ty, next.ty);
	int              speed   = npc->get_frame_time();
	if (speed <= 0) {
		speed = gwin->get_std_delay();
	}
	for (int k = 0; k < count; ++k) {
		Actor* each = line[k];
		if (each->is_dead() || each->in_queue()) {
			continue;    // (Walking a path back to its spot.)
		}
		Tile_coord spot = pos + Spot_offset(count, k, face, mirrored);
		spot.tz         = pos.tz;
		if (const Tile_coord kept = Spot_on_leaders_side(each, npc, spot); kept != spot) {
			if (std::FILE* log = Party_log()) {
				std::fprintf(
						log, "  %d %s spot %d,%d behind a wall: %d,%d\n", k, each->get_name().c_str(), spot.tx, spot.ty, kept.tx,
						kept.ty);
			}
			spot = kept;
		}
		// (2026-11-25) one step a step never closes the gap to
		// a spot that moves as fast (after a turn, a follower was left half
		// way, the party strung out in a line).  Three tiles or more off,
		// it walks there half again as fast as the leader, aiming where the
		// spot will be, then steps with the rest.
		const Tile_coord at  = each->get_tile();
		const int        off = at.distance(spot);
		// (2026-11-30) inside a building with the leader out of
		// it, or the other way round (it went in or out and turned): not
		// pressed against the wall toward its spot, but after the leader,
		// by the door.
		if (Under_roof(at) != Under_roof(pos)) {
			const bool walking = each->walk_path_to_tile(pos, std::max(speed * 2 / 3, 50), 0, 2, 1);
			if (std::FILE* log = Party_log()) {
				std::fprintf(
						log, "  %d %s %s at %d,%d (the leader %s): %s\n", k, each->get_name().c_str(),
						Under_roof(at) ? "INSIDE" : "OUTSIDE", at.tx, at.ty, Under_roof(pos) ? "is inside" : "is outside",
						walking ? "path to the leader" : "no path");
			}
			if (walking) {
				continue;
			}
		}
		// Is its spot ahead of it, the way the leader goes (moving away), or
		// behind it (coming toward it)?
		const int toward = ahead_x * Tile_coord::delta(at.tx, spot.tx) + ahead_y * Tile_coord::delta(at.ty, spot.ty);
		// Not to a spot coming toward it: the path goes where the spot was.
		// Turning around, the last in the formation walked back the whole
		// length of it while the party went the other way, and was left
		// far behind.  Stepping, they meet half way.
		if (off >= 3 && toward >= 0) {
			const int  lead_steps = std::min(off / 2, 3);
			Tile_coord goal       = spot + Tile_coord(ahead_x * lead_steps, ahead_y * lead_steps, 0);
			// A few tiles at a time, so it aims again as the spot moves.
			constexpr int leg = 4;
			goal.tx           = at.tx + std::clamp(Tile_coord::delta(at.tx, goal.tx), -leg, leg);
			goal.ty           = at.ty + std::clamp(Tile_coord::delta(at.ty, goal.ty), -leg, leg);
			goal.tz           = pos.tz;
			// Not into a building either (2026-11-29: the spot was kept out,
			// but the goal ahead of it went in by the door).
			goal = Spot_on_leaders_side(each, npc, goal);
			// Outdoors, not through a house (in at one door, out another).
			const No_closed_doors outdoors(!Under_roof(pos));
			// Only a way straight there (2026-11-30: the pathfinder took
			// followers round whole buildings to reach a spot; stepping,
			// they slide along the wall and catch up past it).
			if (Straight_way(each, at, goal) && each->walk_path_to_tile(goal, std::max(speed * 2 / 3, 50), 0, 1, 1)) {
				if (std::FILE* log = Party_log()) {
					std::fprintf(
							log, "  %d %s at %d,%d spot %d,%d off %d: path to %d,%d\n", k, each->get_name().c_str(), at.tx, at.ty,
							spot.tx, spot.ty, off, goal.tx, goal.ty);
				}
				continue;
			}
		}
		const int guide = Formation_guide(count, k);
		Actor*    ahead = guide >= 0 && !line[guide]->is_dead() ? line[guide] : npc;
		step(each, ahead, dir, spot, true);
		if (std::FILE* log = Party_log()) {
			const Tile_coord now = each->get_tile();
			std::fprintf(
					log, "  %d %s at %d,%d spot %d,%d off %d: %s\n", k, each->get_name().c_str(), at.tx, at.ty, spot.tx, spot.ty,
					off, now == at ? "no step" : "step");
		}
	}
}

/*
 *  (2026-11-25) where a follower's spot in the formation is
 *  now, for one walking back to the party (Actor::follow).
 *
 *  Output: false if it has none (not walking in formation).
 */

bool Party_manager::formation_spot(const Actor* npc, Tile_coord& spot) const {
	const Actor* leader = gwin->get_main_actor();
	if (!leader || npc == leader || formation_face < 0) {
		return false;
	}
	const std::vector<Actor*> line = formation_members(leader);
	const auto                it   = std::find(line.begin(), line.end(), npc);
	if (it == line.end()) {
		return false;
	}
	const int count = static_cast<int>(line.size());
	spot            = leader->get_tile() + Spot_offset(count, static_cast<int>(it - line.begin()), formation_face, mirrored);
	spot.tz         = leader->get_lift();
	spot            = Spot_on_leaders_side(const_cast<Actor*>(npc), leader, spot);
	return true;
}

/*
 *  Is the ground at a tile poisonous (a swamp)?  Only the flat counts, and
 *  only for one standing on the ground (lift 0), as Actor::step has it.
 */

static bool Is_poison_ground(Game_map* map, int tx, int ty) {
	tx               = (tx + c_num_tiles) % c_num_tiles;
	ty               = (ty + c_num_tiles) % c_num_tiles;
	Map_chunk* chunk = map->get_chunk_safely(tx / c_tiles_per_chunk, ty / c_tiles_per_chunk);
	if (!chunk) {
		return false;
	}
	const ShapeID flat = chunk->get_flat(tx % c_tiles_per_chunk, ty % c_tiles_per_chunk);
	return flat.get_shapenum() != -1 && flat.get_info().has_contact_effect();
}

/*
 *  Would stepping onto a tile poison an NPC (swamp, without boots)?
 */

static bool Poisons(Actor* npc, const Tile_coord& to) {
	if (!Party_original_walk() || to.tz != 0) {    // (Stock Exult doesn't avoid swamps.)
		return false;
	}
	const int  tx    = (to.tx + c_num_tiles) % c_num_tiles;
	const int  ty    = (to.ty + c_num_tiles) % c_num_tiles;
	Map_chunk* chunk = npc->get_map()->get_chunk_safely(tx / c_tiles_per_chunk, ty / c_tiles_per_chunk);
	if (!chunk) {
		return false;
	}
	bool water;
	bool poison;
	Actor::get_tile_info(npc, Game_window::get_instance(), chunk, tx % c_tiles_per_chunk, ty % c_tiles_per_chunk, water, poison);
	return poison;
}

// Where the leader has been, latest first (Leader_trail[0] is where it is).
static std::vector<Tile_coord> Leader_trail;
// Steps left walking one behind another for a door.
static int Door_file_left = 0;

/*
 *  (2026-11-01) through doorways in single file.  The
 *  formation's spots, two tiles behind and to each side, could land in the
 *  pocket between an open door's leaf and the wall, and a follower there
 *  stayed behind (followers take steps, they don't find paths).  While a
 *  door (open or closed) is within 3 tiles of the leader or a follower,
 *  each follower instead steps into the tile the one ahead of it just
 *  left, so the party threads through behind the leader.
 *
 *  (2026-11-20) the same along swamps and through narrow
 *  passages.  The formation's spots fan out two tiles to each side, so on
 *  a dry path through a swamp someone always waded in and was poisoned,
 *  and in a corridor the outer ones bumped along the walls.  Single file
 *  also while swamp ground is within 3 tiles of anyone in the party on
 *  the ground, or while anyone has walls (not party members) within 2
 *  tiles on both sides, and for a few steps after, so the party doesn't
 *  flip between the two at the edges.  Here they walk not one right
 *  behind another (their figures overlapped) but in two columns along
 *  the leader's trail, a row every two of its steps, one tile to each
 *  side of it.  A spot that would be wall or swamp puts that one on the
 *  trail itself, alone in its row, so on a path one tile wide they go in
 *  single file, two tiles apart.
 *
 *  Output: false (formation as usual) with no reason for single file.
 */

bool Party_manager::single_file(Actor* leader, int dir) const {
	// How far 'at' is from the nearest tile of 'door'.
	auto door_distance = [](Game_object* door, const Tile_coord& at) {
		const TileRect foot = door->get_footprint();
		const int      dx   = std::max({foot.x - at.tx, at.tx - (foot.x + foot.w - 1), 0});
		const int      dy   = std::max({foot.y - at.ty, at.ty - (foot.y + foot.h - 1), 0});
		return std::max(dx, dy);
	};
	const Tile_coord pos = leader->get_tile();
	// Remember the trail (afresh after a jump, as by a teleport).
	if (!Leader_trail.empty()) {
		const Tile_coord& last = Leader_trail.front();
		if (last.distance_2d(pos) > 2 || std::abs(last.tz - pos.tz) > 4) {
			Leader_trail.clear();
		}
	}
	if (Leader_trail.empty() || Leader_trail.front() != pos) {
		Leader_trail.insert(Leader_trail.begin(), pos);
		if (Leader_trail.size() > 24) {
			Leader_trail.pop_back();
		}
	}
	Game_object_vector found;
	Game_object::find_nearby(found, pos, c_any_shapenum, 12, 0);
	std::vector<Game_object*> doors;
	for (Game_object* obj : found) {
		if (obj->get_info().is_door() && !obj->get_owner()) {
			doors.push_back(obj);
		}
	}
	// (2026-11-29) for a follower, only a door the leader's
	// trail went by (within a tile): walking along a street, one near a
	// house's door put the party in single file, and they followed one
	// another in through it.
	auto on_trail = [&](Game_object* door) {
		return std::any_of(Leader_trail.begin(), Leader_trail.end(), [&](const Tile_coord& t) {
			return door_distance(door, t) <= 1;
		});
	};
	auto near_door = [&](const Actor* who) {
		const Tile_coord at       = who->get_tile();
		const bool       follower = who != leader;
		return std::any_of(doors.begin(), doors.end(), [&](Game_object* door) {
			return std::abs(door->get_lift() - at.tz) <= 4 && door_distance(door, at) <= 3 && (!follower || on_trail(door));
		});
	};
	Game_map* map        = leader->get_map();
	auto      near_swamp = [&](const Actor* who) {
        const Tile_coord at = who->get_tile();
        if (at.tz != 0 || !map) {
            return false;
        }
        for (int dy = -3; dy <= 3; ++dy) {
            for (int dx = -3; dx <= 3; ++dx) {
                if (Is_poison_ground(map, at.tx + dx, at.ty + dy)) {
                    return true;
                }
            }
        }
        return false;
	};
	// Blocked, but not by one of the party?
	auto is_wall = [&](Actor* who, Tile_coord t) {
		if (!who->is_blocked(t)) {
			return false;
		}
		auto in_party_at = [&](Actor* each) {
			Tile_coord at = t;
			at.tz         = each->get_lift();
			return each != who && each->blocks(at);
		};
		if (in_party_at(leader)) {
			return false;
		}
		for (size_t i = 0; i < validcnt; ++i) {
			if (in_party_at(valid[i])) {
				return false;
			}
		}
		return true;
	};
	// How many tiles to a wall to one side (0 if none within 4, or 3 on
	// a diagonal, about the same distance).
	const int reach     = dir % 2 ? 3 : 4;
	auto      wall_side = [&](Actor* who, int sdir) {
        Tile_coord t = who->get_tile();
        for (int n = 1; n <= reach; ++n) {
            t = t.get_neighbor(sdir);
            if (is_wall(who, t)) {
                return n;
            }
        }
        return 0;
	};
	// Walls on both sides, across the way the party goes, too close for
	// the formation (it fans out six tiles to each side)?
	auto in_passage = [&](Actor* who) {
		return wall_side(who, (dir + 2) % 8) && wall_side(who, (dir + 6) % 8);
	};
	const bool lead_door    = near_door(leader);
	const bool lead_swamp   = !lead_door && near_swamp(leader);
	const bool lead_passage = !lead_door && !lead_swamp && in_passage(leader);
	bool       door         = lead_door;
	bool       other        = lead_swamp || lead_passage;
	for (size_t i = 0; !door && i < validcnt; ++i) {
		if (valid[i] != leader && !valid[i]->is_dead()) {
			door  = near_door(valid[i]);
			other = other || (!door && (near_swamp(valid[i]) || in_passage(valid[i])));
		}
	}
	if (std::FILE* log = Party_log()) {
		{
			std::fprintf(
					log, "%d,%d,%d dir %d  leader: door %d swamp %d walls %d/%d  party: door %d other %d  left %d/%d\n", pos.tx,
					pos.ty, pos.tz, dir, lead_door, lead_swamp, wall_side(leader, (dir + 6) % 8), wall_side(leader, (dir + 2) % 8),
					door, other, single_file_left, Door_file_left);
			std::fflush(log);
		}
	}
	if (door) {
		Door_file_left = 4;
	} else if (Door_file_left > 0) {
		--Door_file_left;
	}
	if (door || other) {
		single_file_left = 4;
	} else if (single_file_left > 0) {
		--single_file_left;
	} else {
		return false;
	}
	// The order: the formation's (its slots, nearest the leader first).
	std::vector<Actor*> line;
	for (size_t i = 0; i < validcnt; ++i) {
		if (valid[i] != leader && !valid[i]->is_dead()) {
			line.push_back(valid[i]);
		}
	}
	std::stable_sort(line.begin(), line.end(), [this](const Actor* a, const Actor* b) {
		return formation_slot(a) < formation_slot(b);
	});
	if (Door_file_left > 0 || Leader_trail.size() < 2) {
		// Through a door: each into the tile the one ahead just left.
		Actor*     ahead = leader;
		Tile_coord left  = pos.get_neighbor((dir + 4) % 8);    // Where the leader came from.
		for (Actor* each : line) {
			const Tile_coord was = each->get_tile();
			if (each->in_queue()) {
				// Walking a path back to the party: it goes on, keeping its
				// place in the line.
				left  = was;
				ahead = each;
				continue;
			}
			step(each, ahead, each->get_direction(left), left);
			if (each->is_dead()) {
				break;
			}
			left  = was;
			ahead = each;
		}
		return true;
	}
	// Two columns along the trail.
	auto good_spot = [&](Actor* who, const Tile_coord& t) {
		return !is_wall(who, t) && !Poisons(who, t);
	};
	std::vector<Tile_coord> dest(line.size());
	std::vector<int>        rows(line.size());
	for (size_t k = 0, row = 1; k < line.size(); ++row) {
		const size_t      at     = std::min(2 * row, Leader_trail.size() - 1);
		const Tile_coord& center = Leader_trail[at];
		const Tile_coord& nearer = Leader_trail[at - 1];
		const int         tdir   = nearer == center ? dir : Get_direction(center.ty - nearer.ty, nearer.tx - center.tx);
		Tile_coord        lspot  = center.get_neighbor((tdir + 6) % 8);
		Tile_coord        rspot  = center.get_neighbor((tdir + 2) % 8);
		lspot.tz = rspot.tz = center.tz;
		if (k + 1 < line.size()) {
			// The one nearer the left spot takes it.
			const Tile_coord a = line[k]->get_tile();
			const Tile_coord b = line[k + 1]->get_tile();
			if (a.distance_2d(rspot) + b.distance_2d(lspot) < a.distance_2d(lspot) + b.distance_2d(rspot)) {
				std::swap(line[k], line[k + 1]);
			}
			if (good_spot(line[k], lspot) && good_spot(line[k + 1], rspot)) {
				dest[k]     = lspot;
				dest[k + 1] = rspot;
				rows[k] = rows[k + 1] = static_cast<int>(row);
				k += 2;
				continue;
			}
		}
		dest[k] = center;
		rows[k] = static_cast<int>(row);
		++k;
	}
	// Front rows first, each following one in the row ahead.
	Actor* ahead     = leader;
	Actor* row_ahead = leader;
	int    cur_row   = 1;
	for (size_t k = 0; k < line.size(); ++k) {
		if (rows[k] != cur_row) {
			cur_row   = rows[k];
			row_ahead = ahead;
		}
		Actor* each = line[k];
		if (each->in_queue()) {
			ahead = each;    // Walking a path back to the party.
			continue;
		}
		step(each, row_ahead, each->get_direction(dest[k]), dest[k]);
		if (!each->is_dead()) {
			ahead = each;
		}
	}
	return true;
}

/*
 *  Get tile to step to, given destination tile (possibly more than 1
 *  step away), and the party's direction.
 */

inline Tile_coord Get_step_tile(
		const Tile_coord& pos,     // Current pos.
		const Tile_coord& dest,    // Desired dest.
		int               dir      // Dir. party is moving (0-7).
) {
	ignore_unused_variable_warning(dir);
	int dx = dest.tx - pos.tx;
	int dy = dest.ty - pos.ty;
	if (dx < -1) {
		dx = -1;    // Limit to 1 tile.
	} else if (dx > 1) {
		dx = 1;
	}
	if (dy < -1) {
		dy = -1;
	} else if (dy > 1) {
		dy = 1;
	}
	return pos + Tile_coord(dx, dy, 0);
}

/*
 *  a follower ahead of the one it follows, in its way (as
 *  when the party turns around), steps out to the side rather than
 *  toward its spot through it.  The side is the one it is on, or else
 *  its spot's.
 *
 *  Output: the tile to step to, or 'pos' if it isn't in the way.
 */

static Tile_coord Aside_step(
		const Tile_coord& pos,     // Current pos.
		const Tile_coord& dest,    // Desired dest.
		const Tile_coord& lpos,    // Where the one it follows is.
		int               dir      // Which way that one walks (0-7).
) {
	static const int dirs[8][2] = {
			{ 0, -1},
            { 1, -1},
            { 1,  0},
            { 1,  1},
            { 0,  1},
            {-1,  1},
            {-1,  0},
            {-1, -1}
    };
	const int fx    = dirs[dir][0];
	const int fy    = dirs[dir][1];
	const int sx    = dirs[(dir + 2) % 8][0];
	const int sy    = dirs[(dir + 2) % 8][1];
	const int rx    = Tile_coord::delta(lpos.tx, pos.tx);
	const int ry    = Tile_coord::delta(lpos.ty, pos.ty);
	const int along = rx * fx + ry * fy;
	const int perp  = rx * sx + ry * sy;
	// Two tiles to the side (diagonals count double, about 3 for 2).
	const int clear = dir % 2 ? 3 : 2;
	if (along <= 0) {
		return pos;    // Behind it.
	}
	if (std::abs(perp) >= clear) {
		// Out of its way: back along the side while its spot is in the
		// way (heading for it would cut back in front of it).
		const int dperp = Tile_coord::delta(lpos.tx, dest.tx) * sx + Tile_coord::delta(lpos.ty, dest.ty) * sy;
		if (std::abs(dperp) < clear) {
			return pos + Tile_coord(-fx, -fy, 0);
		}
		return pos;
	}
	int side = perp > 0 ? 1 : (perp < 0 ? -1 : 0);
	if (!side) {
		const int dperp = Tile_coord::delta(lpos.tx, dest.tx) * sx + Tile_coord::delta(lpos.ty, dest.ty) * sy;
		side            = dperp < 0 ? -1 : 1;
	}
	return pos + Tile_coord(side * sx, side * sy, 0);
}

/*
 *  Find the party member occupying a given tile, starting with a given
 *  party #.
 *  Note:   Maybe it should check a rectangle of tiles someday if we want
 *      to have NPC's bigger than 1 tile.
 */

static Actor* Find_member_blocking(
		Tile_coord pos,     // Position to check.
		int        first    // Party ID to start with.
) {
	Game_window*   gwin  = Game_window::get_instance();
	Party_manager* pman  = gwin->get_party_man();
	const int      count = pman->get_count();

	for (int i = first; i < count; i++) {
		Actor* npc = gwin->get_npc(pman->get_member(i));
		assert(npc != nullptr);
		pos.tz = npc->get_lift();    // Use NPC's, since it might be up/dn
		//   by a step.
		if (npc->blocks(pos)) {
			return npc;    // Found.
		}
	}
	return nullptr;
}

/*
 *  Get the direction from a tile to NPC's position.
 */

inline int Get_dir_from(Actor* npc, Tile_coord& from) {
	const Tile_coord pos = npc->get_tile();
	return Get_direction(from.ty - pos.ty, pos.tx - from.tx);
}

/*
 *  Is the straight path to the leader clear, and less than 5 tiles?
 */

inline bool Clear_to_leader(
		Actor* npc, Actor* leader,
		Tile_coord from    // Start from here.
) {
	const Tile_coord dest = leader->get_tile();
	int              dist = leader->distance(from);
	if (dist > 4) {
		return false;    // Too far.
	}
	// (2026-12-12) 'from' the leader's own tile (a follower in single file
	// stepping where the leader stands as it turns round): not a step to take,
	// and '--dist' from 0 never reached 0, so the game hung here.
	if (dist < 1) {
		return false;
	}
	while (--dist) {    // Check tiles up to there.
		const int  dir  = Get_dir_from(leader, from);
		Tile_coord next = from.get_neighbor(dir);
		if (npc->is_blocked(next, &from)) {
			Actor* bnpc = Find_member_blocking(next, 0);
			if (!bnpc) {
				return false;    // Blocked by non-party-member.
			}
			next.tz = bnpc->get_lift();
		}
		from = next;
	}
	const int difftz = from.tz - dest.tz;    // Check diff. in z-coords.
	return difftz * difftz <= 1;             // Can't be more than 2.
}

/*
 *  Get a notion of 'cost' for stepping to a particular tile.
 *
 *  Output: Currently, 10000 if blocked, or (dist)**2.
 */

const int max_cost = 10000;

static int Get_cost(
		Actor*            npc,                        // NPC to take the step.
		Actor*            leader,                     // NPC he's following.
		Tile_coord        to,                         // Tile to step to.
		Actor**           find_blocking = nullptr,    // Returns blocking party member.
		const Tile_coord* dest          = nullptr     // Its spot in the formation.
) {
	int cost = 0;
	if (find_blocking) {
		*find_blocking = nullptr;
	}
	if (npc->is_blocked(to)) {    // (To.tz is updated.)
		// Can't go there.
		if (find_blocking) {
			// Find member we can swap with.
			*find_blocking = Find_member_blocking(to, 1 + npc->get_party_id());
			if (!*find_blocking) {
				return max_cost;
			}
			to.tz = (*find_blocking)->get_lift();
			cost += 1;    // Assess one point to swap.
		} else {
			return max_cost;
		}
	}
	const Tile_coord lpos   = leader->get_tile();
	const int        difftz = to.tz - lpos.tz;
	const int    // Measure closeness.
			diffty
			= Tile_coord::delta(to.ty, lpos.ty);
	const int difftx = Tile_coord::delta(to.tx, lpos.tx);
	// Get dist**2 in x-y plane.
	const int xydist2 = diffty * diffty + difftx * difftx;
	cost += difftz * difftz;
	if (dest) {
		// toward its spot.  Going by closeness to the one it
		// follows, one on the formation's edge kept in its way (a bush,
		// say) stepped in toward the middle, then back out.
		const int dy = Tile_coord::delta(to.ty, dest->ty);
		const int dx = Tile_coord::delta(to.tx, dest->tx);
		cost += dx * dx + dy * dy;
	} else {
		cost += xydist2;
	}
	// around swamp, rather than through it.
	if (Poisons(npc, to)) {
		cost += 32;
	}
	if (xydist2 > 2) {    // More than 1 tile away?
		// Check 1 more tile towards leader.
		if (!Clear_to_leader(npc, leader, to)) {
			cost += 16;    // If blocked, try to avoid.
		}
	}
	return cost;
}

/*
 *  Take best step to follow the leader.
 *
 *  Output: True if a step taken.
 */

static bool Take_best_step(
		Actor* npc, Actor* leader,
		Tile_coord&       pos,              // Current pos.
		int               frame,            // Frame to show.
		int               dir,              // Direction we want to go.
		bool              swap = true,      // Trade places with one in the way?
		const Tile_coord* dest = nullptr    // Its spot.
) {
	static const int deltadir[] = {0, 1, 7, 2, 6, 3, 5};

	int        best_cost = max_cost + 8;
	Tile_coord best(-1, -1, -1);
	Actor*     best_in_way = nullptr;
	for (const int i : deltadir) {
		const int        diri = (dir + i) % 8;
		const Tile_coord to   = pos.get_neighbor(diri);
		Actor*           in_way;    // Fudge cost with diff. in dir.
		const int        cost = Get_cost(npc, leader, to, swap ? &in_way : nullptr, dest);
		if (!swap) {
			in_way = nullptr;
		}
		if (cost < best_cost) {
			best_cost   = cost;
			best_in_way = in_way;
			best        = to;
		}
	}
	if (best_cost >= max_cost) {
		return false;
	}
	if (!best_in_way) {    // Nobody in way?
		return npc->step(best, frame);
	}
	best = best_in_way->get_tile();    // Swap positions.
	Game_object_shared npc_keep;
	Game_object_shared best_keep;
	npc->remove_this(&npc_keep);
	best_in_way->remove_this(&best_keep);
	npc->change_frame(frame);    // Appear to take a step.
	npc->move(best);
	best_in_way->move(pos);
	return true;
}

/*
 *  See if a step is reasonable.  This is the first test made.
 */

inline bool Is_step_okay(
		Actor*     npc,       // NPC to take the step.
		Actor*     leader,    // NPC he's following.
		Tile_coord to         // Tile to step to.
) {
	if (npc->is_pos_invalid() || npc->is_blocked(to)) {    // (To.tz is updated.)
		return false;
	}
	// not into swamp from dry ground (the best step avoids it).
	if (Poisons(npc, to) && !Poisons(npc, npc->get_tile())) {
		return false;
	}
	int difftz = to.tz - leader->get_lift();
	difftz *= difftz;    // Deltaz squared.
	if (difftz > 4) {    // More than 2?
		return false;    // We'll want to find best dir.
	}
	// How close in XY?
	const int dist = leader->distance(to);
	if (dist == 1) {
		return difftz <= 1;    // 1 tile away, so want dz <= 1.
	}
	return Clear_to_leader(npc, leader, to);    // Couldn't take a 2nd step.
}

/*
 *  Move one follower to its destination (if possible).
 *
 *  Output: Direction (0-7) moved (or given 'dir' if we don't move).
 */

int Party_manager::step(
		Actor*            npc,
		Actor*            leader,    // Who NPC is following.
		int               dir,       // Direction we're walking (0-7).
		const Tile_coord& dest,      // Destination tile.
		bool              aside      // Out of the leader's way.
) const {
	Tile_coord pos = npc->get_tile();    // Current position.
	// Out of the way of the party's leader (followers ahead of it when it
	// turns around), going by which way it really goes.
	Actor*     from = lead ? lead : leader;
	Tile_coord to   = aside && npc != from ? Aside_step(pos, dest, from->get_tile(), lead ? lead_dir : dir) : pos;
	if (to == pos) {
		to = Get_step_tile(pos, dest, dir);
	}
	if (to.tx == pos.tx && to.ty == pos.ty) {
		return dir;    // Not moving.
	}
	// TEST:
	if (npc->in_queue() || npc->is_moving()) {
		cout << npc->get_name() << " shouldn't be stepping!" << endl;
	}
	// face the way it steps, one of four the way the Avatar's
	// are picked (Get_direction4: a diagonal faces east or west).  The
	// party's direction was used, and followers behind followers got it as
	// one of eight, halved, so walking southwest some faced south while
	// the Avatar faced west.
	// Stepping about the way the leader goes (within 45 degrees), it faces
	// as the leader does: going northeast, a step north or east (the
	// formation's steps are a mix) faces east, as the Avatar does.
	int       face  = static_cast<int>(Get_direction4(pos.ty - to.ty, to.tx - pos.tx));
	const int going = Get_direction(pos.ty - to.ty, to.tx - pos.tx);
	if (lead && std::min((going - lead_dir + 8) % 8, (lead_dir - going + 8) % 8) <= 1) {
		face = lead_face;
	}
	// Turning right around, a step facing sideways first.
	face                        = Turning_facing(npc->get_dir_facing(), face);
	Frames_sequence* frames     = npc->get_frames(face);
	int&             step_index = npc->get_step_index();
	if (!step_index) {    // First time?  Init.
		step_index = frames->find_unrotated(npc->get_framenum());
	}
	// Get next (updates step_index).
	const int frame = frames->get_next(step_index);
	// Want dz<=1, dx<=2, dy<=2.
	if (Is_step_okay(npc, leader, to) && npc->step(to, frame))
		;
	// Could have died from stepping on
	//   something.
	// no trading places right after a turn (they flicked
	// through one another).
	else if (npc->is_dead() || !Take_best_step(npc, leader, pos, frame, npc->get_direction(dest), turn_steps_left == 0, &dest)) {
		// Failed to take a step.
		cout << npc->get_name() << " failed to take a step" << endl;
		frames->decrement(step_index);
		return dir;
	}
	return Get_dir_from(npc, pos);
}

/*
 *  Move one follower to its destination (if possible).
 *
 *  Output: Direction (0-7) moved (or given 'dir' if we don't move).
 */

int Party_manager::step_stock(
		Actor*            npc,
		Actor*            leader,    // Who NPC is following.
		int               dir,       // Direction we're walking (0-7).
		const Tile_coord& dest       // Destination tile.
) const {
	Tile_coord       pos = npc->get_tile();    // Current position.
	const Tile_coord to  = Get_step_tile(pos, dest, dir);
	if (to.tx == pos.tx && to.ty == pos.ty) {
		return dir;    // Not moving.
	}
	// TEST:
	if (npc->in_queue() || npc->is_moving()) {
		cout << npc->get_name() << " shouldn't be stepping!" << endl;
	}
	Frames_sequence* frames     = npc->get_frames(dir);
	int&             step_index = npc->get_step_index();
	if (!step_index) {    // First time?  Init.
		step_index = frames->find_unrotated(npc->get_framenum());
	}
	// Get next (updates step_index).
	const int frame = frames->get_next(step_index);
	// Want dz<=1, dx<=2, dy<=2.
	if (Is_step_okay(npc, leader, to) && npc->step(to, frame))
		;
	// Could have died from stepping on
	//   something.
	else if (npc->is_dead() || !Take_best_step(npc, leader, pos, frame, npc->get_direction(dest))) {
		// Failed to take a step.
		cout << npc->get_name() << " failed to take a step" << endl;
		frames->decrement(step_index);
		return dir;
	}
	return Get_dir_from(npc, pos);
}

Actor* Party_manager::get_actor(int i) const {
	if (i == -1) {
		return gwin->get_main_actor();
	} else if (i < -1 || size_t(i) >= party_count) {
		return nullptr;
	}

	return gwin->get_npc(partyman->party[i]);
}

/*
 *  The party's doors: held open until the last of the party is through.
 */

namespace {
	struct Door_closing {
		Game_object_weak door;
		Game_object_weak walker;    // Who opened it; it must be through first.
		Tile_coord       tile;      // The door's tile when closed.
		TileRect         foot;      // Its footprint when closed.
		bool             horizontal = false;
		int              side       = 0;    // The side it was opened from: -1 or 1.
		uint32           opened     = 0;
	};

	std::vector<Door_closing> doors_closing;

	// Which side of the door a tile is on: -1 or 1, or 0 in the doorway.
	int Door_side(const Door_closing& d, const Tile_coord& t) {
		const int at    = d.horizontal ? t.ty : t.tx;
		const int start = d.horizontal ? d.foot.y : d.foot.x;
		const int size  = d.horizontal ? d.foot.h : d.foot.w;
		return at < start ? -1 : (at >= start + size ? 1 : 0);
	}

	// Toggle a door as NPCs do: quality 0, so only the door's own toggle runs.
	void Toggle_door(Game_window* gwin, Actor* actor, Game_object* door) {
		ignore_unused_variable_warning(gwin, actor);
		const int savequal = door->get_quality();
		door->set_quality(0);
		door->activate();
		door->set_quality(savequal);
	}

	// Remember 'door', opened by 'walker' from 'from', to close later.
	void Close_later(Actor* walker, Game_object* door, const Tile_coord& from) {
		Door_closing closing;
		closing.door       = weak_from_obj(door);
		closing.walker     = weak_from_obj(walker);
		closing.tile       = door->get_tile();
		closing.foot       = door->get_footprint();
		closing.horizontal = closing.foot.w > closing.foot.h;
		closing.side       = Door_side(closing, from);
		closing.opened     = SDL_GetTicks();
		if (std::FILE* log = Party_log()) {
			std::fprintf(
					log, "door at %d,%d opened from %d,%d (side %d%s)\n", closing.tile.tx, closing.tile.ty, from.tx, from.ty,
					closing.side, closing.side ? "" : ": the doorway, not closed later");
			std::fflush(log);
		}
		if (!closing.side) {
			return;    // Opened from the doorway: no side to wait on.
		}
		for (Door_closing& each : doors_closing) {
			if (each.tile == closing.tile) {
				each = closing;    // Opened again: wait anew.
				return;
			}
		}
		doors_closing.push_back(closing);
	}

	// The party: whoever is still to come through counts (not the dead, the
	// sleeping, the paralyzed, or ones far off, held back or left behind).
	bool Party_still_coming(const Door_closing& d) {
		Game_window* gwin = Game_window::get_instance();
		Actor*       party[10];
		const int    count = gwin->get_party(&party[0], 1);
		for (int i = 0; i < count; ++i) {
			Actor* each = party[i];
			if (!each || !each->can_act() || !each->get_chunk()) {
				continue;
			}
			const Tile_coord t = each->get_tile();
			if (t.distance_2d(d.tile) > 12 || std::abs(t.tz - d.tile.tz) > 4) {
				continue;
			}
			if (Door_side(d, t) != -d.side) {
				return true;    // On the near side, or in the doorway.
			}
		}
		return false;
	}

	// One waiting door: true once it is closed or given up on.
	bool Close_if_through(Door_closing& d) {
		auto   walker = d.walker.lock();
		Actor* actor  = walker ? walker->as_actor() : nullptr;
		auto   log_it = [&d](const char* what) {
            if (std::FILE* log = Party_log()) {
                std::fprintf(log, "door at %d,%d: %s\n", d.tile.tx, d.tile.ty, what);
                std::fflush(log);
            }
		};
		if (!actor || SDL_GetTicks() - d.opened > 30000) {
			log_it("given up, left open");
			return true;    // Given up (the door stays open).
		}
		if (Door_side(d, actor->get_tile()) != -d.side) {
			// The opener never went through: gone the other way.
			if (actor->get_tile().distance_2d(d.tile) > 8) {
				log_it("the opener went the other way, left open");
				return true;
			}
			return false;
		}
		if (Party_still_coming(d)) {
			return false;
		}
		// Not on anyone else standing in the doorway.
		Actor_vector nearby;
		Game_object::find_nearby_actors(nearby, d.tile, c_any_shapenum, 4);
		for (const auto* other : nearby) {
			const Tile_coord t = other->get_tile();
			if (!other->is_dead() && d.foot.has_point(t.tx, t.ty)) {
				return false;
			}
		}
		Game_object_shared door = d.door.lock();
		if (!door) {
			// Opening a door can swap it for another object (its open shape):
			// the open door nearest where it was.
			Game_object_vector found;
			Game_object::find_nearby(found, d.tile, c_any_shapenum, 2, 0);
			for (auto* obj : found) {
				if (obj->get_info().is_door() && !obj->is_closed_door() && !obj->get_owner()) {
					door = obj->shared_from_this();
					break;
				}
			}
		}
		if (door && door->get_info().is_door() && !door->is_closed_door()) {
			Toggle_door(Game_window::get_instance(), actor, door.get());
			log_it("closed behind the party");
		} else {
			log_it("no open door found there to close");
		}
		return true;
	}

	// Followers step after the leader and never open a door themselves (only a
	// long walk's path does), so one shut in when the leader is just outside
	// stood behind the door for good.  Every frame: a
	// follower that hasn't moved for 2 seconds, with a closed door beside it
	// and the one it follows on the other side, gets the door opened, to close
	// once the party is through.  One boxed in beside an open
	// door walks round it, or with no way round is put beside its leader.
	void Unstick_followers() {
		Game_window*  gwin          = Game_window::get_instance();
		constexpr int lost_distance = 12;    // Tiles from the leader: left behind.

		// Stuck: no nearer the one it follows for 2.5 seconds (a trapped
		// follower may shuffle on the spot, so standing still isn't the test).
		struct Progress {
			int    best  = 0;    // Nearest it has come (tiles).
			uint32 since = 0;
		};

		static std::vector<std::pair<int, Progress>> progress;    // By NPC number.
		const uint32                                 now    = SDL_GetTicks();
		Actor*                                       leader = gwin->get_main_actor();
		Actor*                                       party[10];
		const int                                    count = gwin->get_party(&party[0], 1);
		// How far 'at' is from the nearest tile of 'door'.
		auto door_distance = [](Game_object* door, const Tile_coord& at) {
			const TileRect foot = door->get_footprint();
			const int      dx   = std::max({foot.x - at.tx, at.tx - (foot.x + foot.w - 1), 0});
			const int      dy   = std::max({foot.y - at.ty, at.ty - (foot.y + foot.h - 1), 0});
			return std::max(dx, dy);
		};
		for (int i = 0; i < count; ++i) {
			Actor* each = party[i];
			if (!each || !leader || each == leader || each->is_dead() || !each->get_chunk()
				|| each->get_schedule_type() != Schedule::follow_avatar || Party_is_held(each) || !each->can_act()) {
				continue;
			}
			const int        npc      = each->get_npc_num();
			auto             found    = std::find_if(progress.begin(), progress.end(), [npc](const auto& entry) {
                return entry.first == npc;
            });
			const Tile_coord at       = each->get_tile();
			const int        distance = leader->get_tile().distance_2d(at);
			if (found == progress.end()) {
				progress.push_back({
						npc, {distance, now}
                });
				continue;
			}
			if (distance < found->second.best || distance <= 2) {
				found->second = {distance, now};    // Coming on, or there.
				continue;
			}
			if (now - found->second.since < 2500) {
				continue;
			}
			found->second = {distance, now};    // Whatever happens, wait again.
			Game_object_vector nearby;
			Game_object::find_nearby(nearby, at, c_any_shapenum, 6, 0);
			// Beside an open door: its leaf can box a follower into the corner
			// by the doorway, and following steps never find the way round.  A
			// real walk to the one it follows; with no way at all, beside them.
			const bool by_open = std::any_of(nearby.begin(), nearby.end(), [&](Game_object* door) {
				return door->get_info().is_door() && !door->is_closed_door() && !door->get_owner() && door_distance(door, at) <= 2;
			});
			if (by_open) {
				if (!each->walk_path_to_tile(leader->get_tile(), 125, 0, 2)) {
					const Tile_coord spot = Map_chunk::find_spot(leader->get_tile(), 3, each);
					if (spot.tx >= 0) {
						each->move(spot);    // Boxed in by an open door.
					}
				}
				continue;
			}
			bool handled = false;
			for (Game_object* door : nearby) {
				if (!door->get_info().is_door() || !door->is_closed_door() || door->get_owner() || door->get_framenum() % 4 >= 2
					|| door_distance(door, at) > 2) {
					continue;    // Not a closed door beside it (or a locked one).
				}
				Door_closing d;
				d.foot            = door->get_footprint();
				d.horizontal      = d.foot.w > d.foot.h;
				const int  mine   = Door_side(d, at);
				const int  theirs = Door_side(d, leader->get_tile());
				const bool across = mine && theirs && mine != theirs && leader->get_tile().distance_2d(at) <= 16;
				if (!across) {
					continue;
				}
				Close_later(each, door, at);
				Toggle_door(gwin, each, door);
				handled = true;
				break;
			}
			// (2026-12-12) left behind for good: not nearer for 2.5 seconds and
			// further off than the formation or a file through a door reaches
			// (eight followers one behind another, and a step or two of lag: 10 tiles).
			// Stepping skips one still busy with something else (a usecode walk,
			// a path that went nowhere), so it stood there while the party went on,
			// even through a door it never reached.  A real walk to the leader;
			// with no way there, beside them.
			if (!handled && distance > lost_distance) {
				if (std::FILE* log = Party_log()) {
					std::fprintf(
							log, "  %s left behind at %d,%d (%d tiles): walk to the leader\n", each->get_name().c_str(), at.tx,
							at.ty, distance);
					std::fflush(log);
				}
				if (!each->walk_path_to_tile(leader->get_tile(), 125, 0, 2)) {
					const Tile_coord spot = Map_chunk::find_spot(leader->get_tile(), 3, each);
					if (spot.tx >= 0) {
						each->move(spot);
					}
				}
			}
		}
	}
}    // namespace

void Party_doors_frame() {
	// Idle (nothing to close, not walking in the original formation): at
	// once.  Otherwise at most ten times a second.
	const bool walking = Party_original_walk();
	if (doors_closing.empty() && !walking) {
		return;
	}
	static uint32 last = 0;
	const uint32  now  = SDL_GetTicks();
	if (now - last < 100) {
		return;
	}
	last = now;
	doors_closing.erase(std::remove_if(doors_closing.begin(), doors_closing.end(), Close_if_through), doors_closing.end());
	if (walking) {
		Unstick_followers();
	}
}

bool Party_door_passed(Actor* walker, Game_object* door, const Tile_coord& from) {
	Game_window* gwin = Game_window::get_instance();
	if (!Party_original_walk() || !walker || !door || (walker != gwin->get_main_actor() && !walker->is_in_party())) {
		return false;    // Not the party's: closed at once, as in Exult.
	}
	Close_later(walker, door, from);
	return true;
}

bool Party_open_door_ahead(Actor* actor, const Tile_coord& tile) {
	if (!Party_original_walk()) {
		return false;    // Stock Exult: the walker slides or stops.
	}
	Game_window* gwin = Game_window::get_instance();
	Game_object* door = Game_object::find_door(tile);
	if (!door || !door->is_closed_door()) {
		return false;
	}
	// Once per door every 1.5 seconds: opening toggles it.
	static Game_object_weak last_door;
	static uint32           last_time = 0;
	const uint32            now       = SDL_GetTicks();
	if (last_door.lock().get() == door && now - last_time < 1500) {
		return true;
	}
	last_door = weak_from_obj(door);
	last_time = now;
	if (door->get_framenum() % 4 >= 2) {
		gwin->get_effects()->add_text(Strings::Locked(), door);
		return true;
	}
	// Remember it, to close it once the party is through.
	Close_later(actor, door, actor->get_tile());
	Toggle_door(gwin, actor, door);
	return true;
}

/*
 *  Hold and follow (the Y key).  The Avatar calls "Hold here!" and the
 *  party waits where it is; "Journey Onward!" (Y again, or a change of
 *  map) and it follows again.  Members who were walking with the party
 *  carry on a few steps the way they were going and stop there.  Held,
 *  each now and then looks around, takes a step or two within a tile of
 *  where it stopped, or says a short idle line.
 */

namespace {
	bool             holding = false;
	std::vector<int> held;    // NPC numbers.
	int              hold_map = -1;

	struct Hold_idle {
		Tile_coord spot;              // Where it stopped.
		uint32     next   = 0;        // Ticks of its next idle action.
		int        steps  = 0;        // Steps left in this little walk.
		bool       placed = false;    // Spot set (once it has stopped).
	};

	std::map<int, Hold_idle> hold_idle;           // By NPC number.
	uint32                   hold_line_at = 0;    // Ticks: the next idle line, by anyone.

	// EXULT_HOLD_LOG=<file>: a line per idle action and settle.
	void Hold_log(const char* fmt, ...)
#ifdef __GNUC__
			__attribute__((format(printf, 1, 2)))
#endif
			;

	void Hold_log(const char* fmt, ...) {
		static FILE* file   = nullptr;
		static bool  opened = false;
		if (!opened) {
			opened = true;
			if (const char* path = std::getenv("EXULT_HOLD_LOG")) {
				file = std::fopen(path, "a");
			}
		}
		if (!file) {
			return;
		}
		va_list args;
		va_start(args, fmt);
		std::fprintf(file, "%u ", static_cast<unsigned>(SDL_GetTicks()));
		std::vfprintf(file, fmt, args);
		std::fputc('\n', file);
		std::fflush(file);
		va_end(args);
	}

	// Stop where it is, standing the way it faces.
	void Hold_stop(Actor* npc) {
		const int facing = npc->get_dir_facing();
		npc->stop();
		npc->set_target(nullptr);
		npc->set_schedule_type(Schedule::wait);
		if ((npc->get_framenum() & 0xf) == Actor::standing) {
			npc->change_frame(npc->get_dir_framenum(facing, Actor::standing));
		}
		hold_idle.erase(npc->get_npc_num());    // A new spot: where it stops.
	}

	void Hold_one(Actor* npc) {
		Game_window* gwin = Game_window::get_instance();
		if (!npc || npc->is_dead() || npc == gwin->get_main_actor()
			|| std::find(held.begin(), held.end(), npc->get_npc_num()) != held.end()) {
			return;
		}
		// Only members walking with the party (or fighting beside it) are held.
		// One usecode has parked (a companion told to wait, the ox outside a
		// cave or at a boat, a loiterer) stays as it is: Y again must not send it
		// after the Avatar.
		const int sched = npc->get_schedule_type();
		if (sched != Schedule::follow_avatar && sched != Schedule::combat) {
			return;
		}
		held.push_back(npc->get_npc_num());
		// Walking with the party (in a step, or between the short walks the
		// party gives followers)?  Then it walks on a few steps the way it was
		// going (the way it faces), a little slower, and stops there, rather
		// than stopping dead.
		const bool walking = !gwin->in_combat() && npc->get_schedule_type() == Schedule::follow_avatar && npc->get_action()
							 && npc->is_moving();
		const int std_ms = gwin->get_std_delay();
		const int speed  = std::clamp(npc->get_frame_time() > 0 ? npc->get_frame_time() : std_ms, std_ms, 2 * std_ms);
		const int facing = npc->get_dir_facing();
		Hold_stop(npc);
		if (!walking) {
			return;
		}
		constexpr static int fx[8] = {0, 1, 1, 1, 0, -1, -1, -1};
		constexpr static int fy[8] = {-1, -1, 0, 1, 1, 1, 0, -1};
		const int            dx    = fx[facing & 7];
		const int            dy    = fy[facing & 7];
		const int            delay = 0;
		const int            steps = 3 + std::rand() % 2;
		const Tile_coord     from  = npc->get_tile();
		const Tile_coord     dest(from.tx + dx * steps, from.ty + dy * steps, from.tz);
		npc->walk_to_tile(dest, speed * 6 / 5, delay, 1);
		Hold_log(
				"%d walks on %d steps %d,%d -> %d,%d (speed %d, delay %d)", npc->get_npc_num(), steps, from.tx, from.ty, dest.tx,
				dest.ty, speed * 6 / 5, delay);
	}

	void Release_one(int num) {
		Game_window* gwin = Game_window::get_instance();
		const auto   at   = std::find(held.begin(), held.end(), num);
		if (at == held.end()) {
			return;    // Not one the hold took.
		}
		held.erase(at);
		hold_idle.erase(num);
		Actor* npc = gwin->get_npc(num);
		// Not a member any more (dismissed, or waiting at home): left as it is.
		if (!npc || npc->is_dead() || npc == gwin->get_main_actor() || !npc->is_in_party()
			|| npc->get_schedule_type() != Schedule::wait) {
			return;
		}
		npc->set_schedule_type(gwin->in_combat() ? Schedule::combat : Schedule::follow_avatar);
	}

	// The Avatar calls the party's order out.
	void Avatar_calls(const char* text) {
		Game_window* gwin   = Game_window::get_instance();
		Actor*       avatar = gwin->get_main_actor();
		if (avatar && !avatar->is_dead() && avatar->get_chunk() && !gwin->get_usecode()->in_usecode()) {
			gwin->get_effects()->remove_text_effect(avatar);
			avatar->say(text);
		}
	}

	// Held members, every frame: stand once a step is done, and now
	// and then look around or take a step or two, within a tile of the spot.
	// Much quieter than loiter: seconds apart, and never in combat.
	void Hold_idle_frame(uint32 now) {
		Game_window* gwin  = Game_window::get_instance();
		const bool   quiet = !gwin->get_usecode()->in_usecode() && !gwin->get_gump_man()->gump_mode();
		for (const int num : held) {
			Actor* npc = gwin->get_npc(num);
			if (!npc || npc->is_dead() || !npc->can_act() || npc->get_flag(Obj_flags::asleep)
				|| npc->get_schedule_type() != Schedule::wait) {
				continue;
			}
			if (npc->get_action()) {
				continue;    // Walking on to where it stops.
			}
			Hold_idle& idle = hold_idle[num];
			if (!idle.placed) {
				idle.placed = true;
				idle.spot   = npc->get_tile();
				idle.next   = now + 5000 + std::rand() % 8000;
			}
			const int base = npc->get_framenum() & 0xf;
			const int dir  = npc->get_dir_facing();
			if (base == Actor::step_right_frame || base == Actor::step_left_frame) {
				npc->change_frame(npc->get_dir_framenum(dir, Actor::standing));    // The step is done.
				Hold_log("%d settles at %d,%d", num, npc->get_tile().tx, npc->get_tile().ty);
			} else if (base != Actor::standing) {
				continue;    // Sitting, kneeling, fighting and so on: left as it is.
			}
			if (!quiet || gwin->in_combat() || now < idle.next) {
				continue;
			}
			const Tile_coord cur = npc->get_tile();
			const int        off = std::max(std::abs(cur.tx - idle.spot.tx), std::abs(cur.ty - idle.spot.ty));
			// Pushed aside further than a tile: back to the spot.
			const bool step = off > 1 || idle.steps > 0 || std::rand() % 4 == 0;
			if (step) {
				Tile_coord dest = idle.spot;
				if (off <= 1 && !(off == 1 && std::rand() % 3 != 0)) {
					// Somewhere else within a tile of the spot, next to us.
					std::vector<Tile_coord> choices;
					for (int dy = -1; dy <= 1; ++dy) {
						for (int dx = -1; dx <= 1; ++dx) {
							const Tile_coord t(idle.spot.tx + dx, idle.spot.ty + dy, cur.tz);
							if (t != cur && std::abs(t.tx - cur.tx) <= 1 && std::abs(t.ty - cur.ty) <= 1) {
								choices.push_back(t);
							}
						}
					}
					dest = choices[std::rand() % choices.size()];
				}
				if (dest != cur) {
					if (idle.steps == 0 && off <= 1) {
						idle.steps = std::rand() % 3 == 0 ? 2 : 1;    // Now and then a second step.
					}
					npc->walk_to_tile(dest, 2 * gwin->get_std_delay(), 0, 1);
					Hold_log(
							"%d steps %d,%d -> %d,%d (spot %d,%d)", num, cur.tx, cur.ty, dest.tx, dest.ty, idle.spot.tx,
							idle.spot.ty);
				}
				idle.steps = std::max(0, idle.steps - 1);
				idle.next  = now + (idle.steps > 0 ? 900 + std::rand() % 700 : 9000 + std::rand() % 12000);
				continue;
			}
			// Now and then, one of them says something (one at a time, half a
			// minute or so apart).
			constexpr int idle_lines = 6;
			if (now >= hold_line_at && std::rand() % 5 == 0) {
				const char* line = Strings::IdleLine(std::rand() % idle_lines);
				gwin->get_effects()->remove_text_effect(npc);
				npc->say(line);
				Hold_log("%d says %s", num, line);
				hold_line_at = now + 25000 + std::rand() % 30000;
				idle.next    = now + 6000 + std::rand() % 8000;
				continue;
			}
			// Look another way: a quarter or half turn.
			constexpr static int turns[] = {2, 6, 2, 6, 4};
			const int            to      = (dir + turns[std::rand() % 5]) % 8;
			npc->change_frame(npc->get_dir_framenum(to, Actor::standing));
			Hold_log("%d looks %d -> %d", num, dir, to);
			idle.next = now + 6000 + std::rand() % 10000;
		}
	}
}    // namespace

bool Party_is_held(const Actor* actor) {
	return holding && actor && std::find(held.begin(), held.end(), actor->get_npc_num()) != held.end();
}

bool Party_holding() {
	return holding;
}

void Party_set_hold(bool hold) {
	if (hold == holding) {
		return;
	}
	Game_window* gwin = Game_window::get_instance();
	if (hold) {
		holding              = true;
		Party_manager* party = gwin->get_party_man();
		for (int i = 0; i < party->get_count(); ++i) {
			Hold_one(gwin->get_npc(party->get_member(i)));
		}
		hold_map = gwin->get_main_actor()->get_map_num();
		Avatar_calls(Strings::HoldHere());
		hold_line_at = static_cast<uint32>(SDL_GetTicks()) + 20000 + std::rand() % 20000;
		return;
	}
	const std::vector<int> was_held = held;
	for (const int num : was_held) {
		Release_one(num);
	}
	held.clear();
	hold_idle.clear();
	holding = false;
	Avatar_calls(Strings::JourneyOnward());
	gwin->get_main_actor()->get_followers();
}

void Party_hold_frame() {
	if (!holding) {
		return;
	}
	static uint32 last = 0;
	const uint32  now  = SDL_GetTicks();
	if (now - last < 100) {
		return;    // Ten times a second is plenty for idling.
	}
	last              = now;
	Game_window* gwin = Game_window::get_instance();
	if (gwin->get_main_actor()->get_map_num() != hold_map) {
		Party_set_hold(false);    // Another map: nobody is left behind.
		return;
	}
	Hold_idle_frame(now);
}

void Party_hold_saving(bool before) {
	if (held.empty()) {
		return;
	}
	Game_window* gwin = Game_window::get_instance();
	for (const int num : held) {
		Actor* npc = gwin->get_npc(num);
		if (npc && !npc->is_dead()) {
			npc->set_schedule_type(before ? Schedule::follow_avatar : Schedule::wait);
		}
	}
}

/*
 *  The party's order (its formation) from the keyboard: Shift+O rings a
 *  face on the faces bar; the arrows move along them, Space picks one up
 *  and puts it down (the others shifting over), Escape puts it back or
 *  finishes.
 */

namespace {
	bool ordering   = false;
	int  order_from = -1;    // Where the one picked up was.

	// A hint centred near the top of the screen, out of the party's way
	// (center_text puts it over the party, mid-screen).
	void Party_top_text(const char* msg) {
		Game_window*     gwin = Game_window::get_instance();
		Effects_manager* eman = gwin->get_effects();
		eman->remove_text_effects();
		if (!*msg) {
			return;
		}
		Shape_manager* sman = Shape_manager::get_instance();
		eman->add_text(msg, (gwin->get_width() - sman->get_text_width(0, msg)) / 2, sman->get_text_height(0));
	}

	void Party_order_hint() {
		Party_top_text(Face_stats::order_held ? Strings::OrderHeld() : Strings::OrderChoose());
	}

	void Party_order_stop() {
		ordering   = false;
		order_from = -1;
		Face_stats::set_order_highlight(-1, false);
		Party_top_text("");
	}
}    // namespace

void Party_order_start() {
	Game_window* gwin = Game_window::get_instance();
	if (!Party_commands_on() || gwin->get_party_man()->get_count() < 2) {
		return;
	}
	// The ring is drawn on the faces bar: with it hidden, say so.
	if (!Face_stats::Visible()) {
		Party_top_text(Strings::FacesHidden());
		return;
	}
	ordering   = true;
	order_from = -1;
	Face_stats::set_order_highlight(0, false);
	Party_order_hint();
}

bool Party_order_key(SDL_Keycode key, bool down) {
	if (!ordering) {
		return false;
	}
	Party_manager* party = Game_window::get_instance()->get_party_man();
	const int      count = party->get_count();
	if (count < 2) {
		Party_order_stop();
		return false;
	}
	int  place = std::clamp(Face_stats::order_place, 0, count - 1);
	bool hold  = Face_stats::order_held;
	int  step  = 0;
	switch (key) {
	case SDLK_LEFT:
	case SDLK_UP:
		step = -1;
		break;
	case SDLK_RIGHT:
	case SDLK_DOWN:
		step = 1;
		break;
	case SDLK_SPACE:
	case SDLK_RETURN:
	case SDLK_KP_ENTER:
		if (down) {
			if (hold) {
				hold = false;    // Put down.
			} else {
				hold       = true;    // Picked up.
				order_from = place;
			}
		}
		break;
	case SDLK_ESCAPE:
		if (down) {
			if (hold) {    // Back where it was.
				if (order_from >= 0 && order_from < count) {
					party->move_member(place, order_from);
					place = order_from;
				}
				hold = false;
			} else {
				Party_order_stop();
				return true;
			}
		}
		break;
	default:
		return false;
	}
	if (down && step) {
		const int to = std::clamp(place + step, 0, count - 1);
		if (hold && to != place) {
			party->move_member(place, to);
		}
		place = to;
	}
	const bool was_held = Face_stats::order_held;
	Face_stats::set_order_highlight(place, hold);
	if (hold != was_held) {
		Party_order_hint();
	}
	return true;
}

void Party_member_left(Actor* npc) {
	if (!npc) {
		return;
	}
	const int num = npc->get_npc_num();
	held.erase(std::remove(held.begin(), held.end(), num), held.end());
	hold_idle.erase(num);
	if (ordering) {
		Party_order_stop();    // The places the ring knows have changed.
	}
	// (A door it opened is closed later or given up on as usual.)
}

static void Party_commands_off() {
	if (holding) {
		Party_set_hold(false);
	}
	if (ordering) {
		Party_order_stop();
	}
}
