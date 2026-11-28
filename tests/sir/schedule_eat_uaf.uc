/*
 *  Headless scenario: Eat and Farmer schedules must survive street maintenance.
 *
 *  Loiter_schedule::now_what() can replace (delete) the NPC's schedule through
 *  try_street_maintenance(). Eat_schedule and Farmer_schedule used to touch
 *  their own members afterwards (heap-use-after-free under ASan).
 *
 *  Fawn at 23:00: NPCs 2 to 120 are moved onto the Avatar's screen
 *  and given a fresh Eat or Farm schedule, over and over. A fresh schedule can
 *  do street maintenance at once and a lit lamp post is only lit once, so many
 *  NPCs on screen make the trigger near-certain inside the run.
 *
 *  Run on an ASan build: the run must print TEST PASS and have no ASan report.
 *    tools/test/run-headless.sh -e <asan exult> -u tests/sir/schedule_eat_uaf.uc -t 60 0x1F7A
 *  Function numbers 0x1F79, 0x1F7A and 0x1F7B are used here; dev-only test code.
 */
const int SCHED_EAT  = 5;
const int SCHED_FARM = 6;
void schedDone object#(0x1F79) () {
	UI_error_message("TEST PASS eat/farm schedules survived the stress rounds");
}

void schedRound object#(0x1F7B) () {
	var n = 2;
	var count = 0;
	var spot = [1052, 1692, 0];
	while (n <= 120) {
		var npc = UI_get_npc_object(-n);
		if (npc && !npc->get_item_flag(DEAD) && !npc->get_item_flag(IN_PARTY)) {
			UI_move_object(npc, [spot[1] + (n % 10), spot[2] + (n / 10), 0]);
			npc->set_schedule_type(SCHED_EAT);
			if (n % 3 == 0) {
				npc->set_schedule_type(SCHED_FARM);
			}
			count = count + 1;
		}
		n = n + 1;
	}
	UI_error_message("TEST INFO round, NPCs moved and rescheduled: " + count);
}

void schedEatUaf 0x1F7A () {
	UI_move_object(PARTY, [1060, 1700, 0]);
	var guard = 0;
	while (UI_game_hour() != 23 && guard < 48) {
		UI_advance_time(HOUR);
		guard = guard + 1;
	}
	UI_error_message("TEST INFO schedule stress, 23:00 in Fawn");
	var t = 10;
	while (t <= 120) {
		script AVATAR after t ticks {
			nohalt;
			call schedRound;
		}
		t = t + 10;
	}
	script AVATAR after 150 ticks {
		nohalt;
		call schedDone;
	}
}
