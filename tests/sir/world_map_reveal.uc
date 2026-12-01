/*
 *  Headless scenario: the world map's reveal intrinsics (docs/world_map.md).
 *
 *  run-headless.sh gives a fresh config, where config/video/worldmap/enabled
 *  is off: each intrinsic must then return 0 and change nothing (stock
 *  unchanged). The "on" results are checked by tools/mui/tests/worldmap.mui,
 *  which drives the same World_map calls with the option on.
 *    tools/test/run-headless.sh -e ./exult -u tests/sir/world_map_reveal.uc -t 60 0x1F7C
 *  Function number 0x1F7C is dev-only test code.
 */
void worldMapReveal object#(0x1F7C) () {
	var area   = UI_world_map_reveal_area(0, 900, 2600, 1100, 2700);
	var place  = UI_world_map_reveal_place("Fawn");
	var quests = UI_world_map_reveal_marks();
	UI_error_message("TEST INFO world map reveal: area " + area + " place " + place + " marks " + quests);
	if (area == 0 && place == 0 && quests == 0) {
		UI_error_message("TEST PASS world map reveals do nothing while the map is off");
	} else {
		UI_error_message("TEST FAIL world map reveals changed something while the map is off");
	}
}
