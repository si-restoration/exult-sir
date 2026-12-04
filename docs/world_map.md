# World map

A full-screen map of the land the Avatar has explored, with the places visited, the quests the Avatar knows and the
player's own pins. Unexplored land is fogged. Edition feature (`feature/world-map`), off by default.

## What it does

- **Opens full screen** from the `WORLD_MAP` key action (unbound by default) or the floating shortcut bar's map
  button. It fills the whole display (`Mui_window::fills_display()`), with the map in the largest square that fits
  and a list of everything shown at the side.
- **Fog of war.** Serpent Isle: the illustrated overworld map (see below). Other games: the game's own cheat-map picture: `<PATCH>/minimaps.vga` (the frame of the current
  map) when it exists, else `sprites/cheatmap` frame 1, mapped as `Cheat_map` in `cheat.cc` does (border 2). The fog
  cell is one chunk (16x16 tiles, 192x192 per map). Each time the Avatar enters a chunk
  (`Main_actor::switched_chunks`, walking or teleporting) a rounded disc of radius 2 chunks round it is revealed.
- **Places show once visited.** The places are the `region` rows of `quest_places.txt`. A place is visited when the
  Avatar's tile is inside its rectangle; from then on its name is drawn at its centre and listed.
- **Quest markers follow the journal.** A row of `quest_places.txt` shows while its quest is `known` or `started`
  (never `completed` or `failed`), its STAGE holds (`known`; `started`; `step:N` while the Nth `step:` line is the
  current step) and its HIDE_WHEN is false. Markers draw above the fog. Rows whose position is a region centre
  (`FIX` = `region`) draw as a ring, the others as a dot; colour by role (giver, target, step). The journal's cheat
  `config/gameplay/quest_journal_show_all` shows every row of every quest.
- **Pins.** The Pin button or `P` asks for a name and drops a pin at the Avatar (default name: the place it is in,
  or `Pin N`). Delete (or the Remove pin button) removes the selected pin after a question. `WORLD_MAP_PIN` drops a
  pin without opening the window. At most 64 pins, 32 characters each.
- **Usecode reveals** (the Fawn Oracle, `design-docs/plots/city-rewards.md` in the mod): see Intrinsics.

Controls: Up/Down (or the pad) choose in the list, which highlights the item on the map; the mouse names an item
on hover and selects it on click; Esc, the X or the key action close it.

## Data

| File | Who writes it | Format |
| --- | --- | --- |
| `<PATCH>/quest_places.txt` | the mod (`mod/serpent_restored/src/quest_places.txt`, branch `content/quest-data`) | documented at the top of that file: place rows `QUEST \| STAGE \| ROLE \| X \| Y \| Z \| MAP \| FIX \| LABEL \| SOURCE [\| HIDE_WHEN]`, `region NAME \| X0 \| Y0 \| X1 \| Y1 \| CX \| CY \| SOURCE [\| KIND]`, `unplaced QUEST \| WHAT \| WHY`. A bad line is reported on stderr as `quest_places.txt:LINE: message` and skipped. Missing file: no markers and no places, fog and pins still work. |
| `<GAMEDAT>/worldmap.dat` | the engine, in the save | text: `worldmap 1`, then `map N <hex>` (the 192x192 bit grid, 4608 bytes as 9216 hex digits, only for maps with something revealed), `place NAME`, `pin MAP TX TY LABEL`, `track QUEST_ID` (only while a quest is tracked) and `surface TX TY` (the last overworld tile, batch 10). Unknown lines are reported and skipped. |
| `worldmap_si.txt` (bundled, `<PATCH>` override) | the engine data, a mod | the overworld's place on the illustrated picture; see "The illustrated overworld map". |
| `<PATCH>/worldmap_si.png` | a mod or player | optional own map art; see "The illustrated overworld map". |

The save carries `worldmap.dat` only when the world map is on and something was explored. There is no placeholder
entry, so a save made with the map off has exactly the entries a stock save has
(`tools/mui/tests/worldmap-stock.sh`).

The mod's test fixture is `quests/mui/quest_places.txt` (ids of `quests/mui/quests.txt`). The real mod file parses
with 0 errors: `quests/worldmap_test --file .../quest_places.txt` reports 102 places, 9 regions, 11 unplaced rows.

## Config keys, key actions, ids

| Key | Default | Meaning |
| --- | --- | --- |
| `config/video/worldmap/enabled` | `no` | The feature. Off: nothing is read, revealed, saved or shown; the key action does nothing and the bar's map button runs its stock action. |
| `config/video/worldmap/quest_markers` | `yes` | Quest markers on the map. |

Both are rows of Options (group World map). Key actions `WORLD_MAP` (0x11D0) and `WORLD_MAP_PIN` (0x11D1), unbound.
Strings 0x11D0-0x11ED of `data/exultmsg.txt`, registry section 18 (block 0x11D0-0x11EF; 0x11EE-0x11EF free). Batch 9 adds 0x11E6 Centre on party, 0x11E7 Track on map, 0x11E8 Stop tracking, 0x11E9 Tracked on map, 0x11EA Points of interest, 0x11EB the legend labels split at `|` in icon order; 0x11DF is the help line. Batch 10 adds 0x11EC (below-ground note) and 0x11ED (below-ground panel line); 0x11EE-0x11EF stay free. No new config key.

## Intrinsics

| Intrinsic | BG | SI | SI beta | Returns |
| --- | --- | --- | --- | --- |
| `UI_world_map_reveal_area(map, x0, y0, x1, y1)` | 0xf6 | 0xf7 | 0xf6 | chunks newly revealed in the tile rectangle |
| `UI_world_map_reveal_place(name)` | 0xf7 | 0xf8 | 0xf7 | 1 if the place exists (marked visited, rectangle revealed), else 0 |
| `UI_world_map_reveal_marks()` | 0xf8 | 0xf9 | 0xf8 | chunks newly revealed within 3 chunks of every marker showing |

All return 0 and change nothing while the map is off. The third is named `_marks` rather than the card's `_quests` so
the intrinsic tables keep their comment column. An oracle that shows the Avatar the land would call:

```usecode
UI_world_map_reveal_place("Fawn");
UI_world_map_reveal_area(0, 858, 1533, 1187, 2007);
UI_world_map_reveal_marks();
```

## Art, icons and interaction (batch 9, the Skyrim / RDR2 / Witcher 3 pass)

- **Art per style** (`quests/worldmap_art.*`, no SDL). Modern grades the cheat-map picture to a cool blue-grey ramp
  with relief and fogs to pale mist with cloud noise. Enhanced grades it to a brown and gold parchment ramp with paper
  grain and fogs to blank parchment. Classic shows the stock picture ungraded with a plain fog. The graded picture is
  cached per game, map and style. Ramps: Modern 0f1b28-2f4a62-7896ae-dbe8f1, Enhanced 2e1f0f-6e4f26-b8924f-efdcaa.
- **Soft fog.** `compose_fog_soft()` blurs the chunk mask (two 3x3 boxes), upsamples 3x and dithers with a Bayer
  matrix, so the edge is soft inside explored chunks. Unexplored chunks never show a backdrop pixel, in any style
  (the spoiler rule; `expect-map-fog clean`). The checkerboard veil is gone from the window; `compose_fog` stays in
  the store for its tests.
- **Icons** (`gumps/Mui_world_icons.*`): town, dungeon, shrine, point of interest, quest giver, quest target, quest
  step, pin, place and the Avatar arrow (facing from `get_dir_facing()`, 4 directions). Two-tone with an outline, at
  least 12 px. The list rows and the legend use the same glyphs. A patch `gumps.vga` may replace them: shape 256
  (`gumps/worldmap_icons`), frames 0-9 in `Map_icon` order. A patch without that shape is ignored.
- **Region kind.** Optional last field of a `region` row: `town`, `dungeon`, `shrine`, `poi`. Absent or unknown means
  a plain place, no error.
- **Legend and filters.** The side column has Quests, Places and Points of interest toggles (window-local, all on),
  a legend (glyph and kind label for the kinds in the list, plus You, never names) and a panel naming the hovered,
  else selected, item (name, kind, quest title and role). Filters hide map items and list rows; pins always show. On
  a short window the column drops the legend, then the panel, then the filters; the list keeps 110 reference px.
- **Names by zoom.** A visited place is named when the zoom passes a threshold taken from its rectangle's larger
  side: 300, 150 and 80 tiles show from zoom 1, 2 and 3, every smaller place from zoom 4. The selected or hovered
  place is always named. Unvisited places never are.
- **Camera.** Zoom and pan ease over 160 ms (ease-out cubic) toward the target, then the window stops repainting.
  Left-drag pans on empty map (pressing a marker selects it). The wheel zooms one level about the cursor; `Z` still
  cycles 1, 2, 4, 8; `+`/`-` zoom. `C`, the Centre on party button and the pad X centre on the Avatar (zoom 2 if at 1).
- **Trackpad (4 Dec).** A two-finger swipe pans the map in any direction with the fingers (10 screen pixels per
  SDL wheel unit, eased like the keys); it never zooms. A pinch zooms one level about the pointer for each 1.3x of
  pinch. A mouse wheel still zooms one level per notch. See "Trackpad and wheel" below.
- **Pad.** The stick pans vertically, page up/down zoom out/in, left/right pan when zoomed, X centres, Y tracks the
  selected quest row.
- **Tracking.** `T`, the Track on map button, or the journal's Track on map button (only while the map is on) tracks
  the selected quest. Its showing markers get a double ring and the panel says "Tracked on map". A tracked quest with
  no marker showing highlights nothing and leaks no position. Saved as the `track` line of `worldmap.dat`. Map off: no
  journal button, nothing tracked.
- **Spoilers.** Markers follow the journal's rules only; names only for visited places; the legend and panel never
  list an unknown quest or an unvisited place; the fog hides the backdrop of unexplored chunks.

## The illustrated overworld map (batch 10)
James (2 Dec): the cheat-map picture shows the interiors and the other lands packed round the island, so the map
now shows the overworld only, on an upscaled, colour-graded copy of the game's own illustrated map.
- **Source art** (rule 13): the picture the player sees when reading the cloth map in game, `SPRITES.VGA` shape 22
  frame 0 (`sprites/map`, `gamemgr/sigame.cc`), 201x200, palette 0. It is read at run time from the installed game
  like any other game art; nothing of it is in the repository, and the box-art scan is not used. It has the frame,
  the runic banner and the compass, and no labels, so our icons and place names stay.
- **Upscale and grade, once per game and style** (`Map_picture` cache in `Mui_world_map.cc`): Enhanced and Modern
  run Exult's own 4xBR (`Xbr4_upscale_8to32` in `imagewin/scale_xbr.cc`, the `Scale_xBR<..., Scaler4xBR>` the
  window scaler uses) to 804x800, then `grade_backdrop_rgb` (`quests/worldmap_art.cc`) mixes the picture's own colour
  with the style ramp and dithers to the palette. Modern keeps 190/256 of the colour, a cooler ramp, a little
  relief and contrast; Enhanced keeps 110/256 on the warm parchment ramp with paper grain; Classic shows the
  picture as stored (1x, point scaled, fog 3x as before). When the view is drawn smaller than the picture it is
  averaged down (`minify_8`), so the dither does not shimmer.
- **Overworld only** (`World_geo`, `quests/worldmap_geo.*`, pure logic). Serpent Isle has one map: its interiors,
  dungeons, Sunrise Isle, the Dream World and the Silver Seed are packed into margin blocks of map 0. A tile is on the
  overworld when it falls inside the picture's world part and in no block. The store never records a chunk that is
  not overworld (`World_store::set_filter`), so walking a dungeon reveals nothing; the picture over a margin block
  (sea and painted land only) clears when an overworld chunk within 3 chunks of it is revealed.
- **Below ground.** Each chunk change on the overworld stores the tile as the last surface tile (`surface X Y` in
  `worldmap.dat`, only while set). Off the overworld the Avatar's arrow is drawn there, the window opens centred on it
  at zoom 2 at least, and the side column says "Below ground. The map shows the entrance you used." (0x11EC). If no
  surface tile is known (an old save), the nearest entrance whose destination is closest is used. Places, quest
  markers and pins below ground are drawn at the surface end of the nearest entrance, and the panel says "Below
  ground: shown at its entrance" (0x11ED).
- **Picture of the world.** `px = a + b * tx`, `py = c + d * ty` in picture pixels, fitted by least squares (each
  axis) to the `point` rows when the file loads. A picture of another size uses the same numbers scaled.
### Data: `worldmap_si.txt`
Bundled in `exult_si.flx` (`data/si/worldmap_si.txt`, `data/si/flx.in` entry after `shortcut_items.txt`, resource
`files/worldmap`). `<PATCH>/worldmap_si.txt` replaces it whole. Black Gate has no file and keeps the cheat-map
layout (a later card). The format is in the file's header:
| Line | Meaning |
| --- | --- |
| `picture W H` | the picture size the numbers are for (201 200) |
| `inner X0 Y0 X1 Y1` | the world part of the picture; outside it is the painted frame, never fogged |
| `decor X0 Y0 X1 Y1 [round]` | painted decoration shown from the start (the banner; the compass, as an ellipse) |
| `point NAME TX TY PX PY` | a calibration point: a tile and its picture pixel |
| `block NAME CX0 CY0 CX1 CY1` | chunks that are not overworld (corners included) |
| `entrance SX SY DX DY` | a surface tile and where it leads, for placing things below ground |
The 12 blocks come from the cheat-map chunk grid matched against the SI Fixes `location_ids.uc` rectangles; the 49
entrances are the teleport eggs of `INITGAME.DAT` from an overworld tile into a block (retail data, before the mod's
map edits). The investigation, scripts and the list are in the mod's `.agents/tasks/world-map/` (findings-v3.md,
entrances-v3.csv, v3-scripts/).
### A player's or mod's own art: `<PATCH>/worldmap_si.png`
Any PNG (RGB or RGBA, alpha ignored). When it exists it is drawn as given, with no upscale and no style grade (only
the palette and the Menu opacity apply). It must have the stock picture's layout (the same frame and island), at any
size; the calibration is scaled by its size. Recommended 1608x1600 (8x); larger pictures are averaged down by a
whole factor to at most 1608 pixels a side, so 3216x3200 also works. A picture with another layout ships its own
`<PATCH>/worldmap_si.txt` with `picture W H` set to the PNG's size, its own `inner`, `decor` and `point` rows
(two points at least, apart in x and in y), and the stock `block` and `entrance` rows.
### Calibration
Twelve landmarks (centroids of `quest_places.txt` rows and `location_ids.uc` regions against the centre of the painted
feature, read from the 4x picture): Fawn, Monitor, Moonshade, Monk Isle, Isle of Crypts, Mad Mage Isle, Sleeping Bull, and
Skullcrusher, Spinebreaker, Glacier, Furnace, Claw. Fit: `px = 21.2 + 0.0613 tx`, `py = 8.8 + 0.0625 ty`.
Residuals in picture pixels (x/y): Fawn 2.5/0.8, Monitor -3.7/0.1, Moonshade 1.2/0.6, Monk Isle 1.5/-1.2, Isle of Crypts
1.9/-1.1, Mad Mage Isle -0.6/0.7, Sleeping Bull -1.2/-1.6, Skullcrusher -1.4/2.9, Spinebreaker -1.3/0.2, Glacier 1.1/-1.1,
Furnace 5.4/0.4, Claw -5.3/-0.6. RMS 3.0, worst 5.4 (Furnace and Claw). The 5.4 px worst error on the 201x200 picture is accepted for now (James, 2 Dec). Held-out check: the fit of the first seven
predicted the five new places to Skullcrusher -1.6/3.3, Spinebreaker -1.7/0.8, Glacier 0.8/-0.6, Furnace 5.1/0.4, Claw
-5.6/-0.5, so the west, north-east and far north are good to 3 px; the south coast (Furnace) and Claw are not. Furnace
(a 850-tile-wide region) and Claw (a thin strip) have no single painted centre, and their errors are opposite, so a
better fit is not available from an affine map; at 4x that is up to 22 screen pixels at zoom 1 on 1720x720, a marker still
inside the same painted feature. The Ice Plains have no tile rectangle (all y < 1024); they were checked by extent: tile
rows 500..1000 map to picture rows 40..71, the painted snow band. Stock sextant mapping is 4-6 px off in the east and
south. `worldmap_test` checks the fit (RMS under 3.2, worst under 6) and that every entrance leads off the overworld.
### Timings (batch 10 fix, headless, UI frame counter, bench lock held, load average 10-12 from other work)
Building the picture once per game and style (4xBR, grade) takes 10.6-11.6 ms, and the first fog compose of the whole
picture a few more. Both happen when a game loads, or when the map is switched on (`Mui_world_map_window::prepare()`,
called from `Game_window::setup_game`, the Options row and the self-test's `worldmap on`), so the first opening only
draws. In batch 10 as reviewed they ran inside the first paint: the first opening's frame took 40.0-55.8 ms (the "1.8-3.1
ms" this section gave was later openings only), and every repaint minified the visible part of the 4x picture again
(UI paint 1.8-3.8 ms p50).
Now the view keeps the whole fogged picture minified at the scale shown, and a pan or a marker change only blits from it;
it is minified again when the scale settles at a new zoom or the fog changes (while the zoom moves, the part on show is
minified as before). A change of the explored area composes the fog again over the changed chunks' rectangle only
(`compose_fog_soft_rect`, plus the three-chunk reach of the margin blocks and the blur's margin), which gives the same
pixels as the whole pass (`worldmap_test`). Whether `<PATCH>/worldmap_si.png` exists is looked up at game load and when
the window opens, not on each paint (that stat was about 1 ms per paint).
Measured with `go-ui.sh` and `worldmap.mui` (open, hold 120 frames, eleven arrow-key pans, hold), Enhanced and Modern:

| size | first paint (whole frame) | UI paint p50/p95 (pans) | frame p50/p95 (pans) | held repaints |
|---|---|---|---|---|
| 960x600 | 12.8-13.5 ms | 0.38-0.43 / 0.56-0.61 ms | 10.3-12.1 / 13.8-16.5 ms | 0 |
| 1146x480 | 12.0-12.9 ms | 0.23-0.24 / 0.23-0.24 ms | 12.9 / 14.1-14.6 ms | 0 |
| 1280x800 | 17.0 ms | 0.71-0.73 / 0.75-0.79 ms | 17.0-17.5 / 17.1-27.6 ms | 0 |
| 1720x720 | 21.9-22.9 ms | 0.57-0.71 / 0.58-1.25 ms | 18.4-26.5 / 18.6-29.2 ms | 0 |

Budget: first paint 40 ms, UI paint 1 ms p50 and 2 ms p95, 0 held. The screenshots of `worldmap-art.mui` (27 shots, three
styles, five sizes, zoom 1 and 3, below ground) are pixel-identical to the build before the change.
Limit: switching the menu style while the game runs builds that style's picture at the next opening (one opening of about
the old cost per style per game).
### Reveal whole map (cheat)
Cheats window, World: a **Reveal whole map** toggle (0x11EE, help 0x11EF), shown only while the world map is on. While on, every chunk counts as revealed and every place as visited, so the fog lifts and all places and points of interest show with their names. It records nothing: the explored grid, visited list and `worldmap.dat` are untouched, and switching it off restores the map as explored. It is session-only (off at start, not saved) and `World_store::clear()` keeps it. Quest markers keep the journal's rule (`quest_journal_show_all` shows all). Test: `worldmap_test` (show_all) and `tools/mui/tests/worldmap-revealall.mui`.

### Trackpad and wheel (4 Dec)
James plays on a MacBook trackpad. SDL 3 (3.4.20 on this Mac; CI may build older 3.x) reports a two-finger
swipe as a mouse wheel event with fractional x and y (macOS "precise" scrolling: SDL sends scrollingDelta x 0.1, and
rounds a real wheel's delta to whole notches). There is no device flag, so `classify_wheel()` in `gumps/Gump.h`
calls an event precise when x or y has a fraction, or when it comes within 300 ms of one (a swipe's whole-number
events and its momentum tail). `integer_x/y` and `direction` do not tell the two apart: both devices fill them.
- **Routing.** `Gump_manager` (modal and non-modal) sends a precise event to `Gump::precise_scroll(x, y, dx, dy)`
  and a notch to `mousewheel_up/down` as before. The default `precise_scroll` adds the amounts up and calls
  `mousewheel_up/down` once per whole unit, so every classic gump (containers, the party inventory's tree and
  list) scrolls at a mouse wheel's rate; before, each tiny trackpad event counted as a full notch. `Mui_window`
  offers the swipe to the widget under the pointer (`Mui_widget::on_scroll`), then falls back to notches.
  `Mui_scroll_view` (Options, the journal, every themed window's body and sidebar) scrolls 10 pixels per unit, with
  the fingers. The conversation panel turns a swipe into whole notches. The world map pans (above).
- **Pinch.** SDL 3.4 added `SDL_EVENT_PINCH_BEGIN/UPDATE/END` (macOS magnify, scale = 1 + magnification). The event
  has no position, so the pinch centre is the pointer (on a trackpad the pointer stays where the pinch is). Built
  against SDL older than 3.4, pinch does nothing; the code is behind `SDL_VERSION_ATLEAST(3, 4, 0)`.
- **Touch.** A trackpad's touches are an indirect touch device; their finger motion is ignored by the touchscreen
  two-finger scroll code (iOS / Android), which would otherwise scroll a second time. Touchscreens are unchanged.
- **Unchanged.** A mouse wheel, the keys, the pad and drag behave as before; the world scroll by wheel (cheat) is
  unchanged. The modal wheel now takes the pointer from the event (`wheel.mouse_x/y`, the same as
  `SDL_GetMouseState` for a real wheel).
- **Tests.** `tools/mui/tests/worldmap.mui` pushes fractional wheel events (`map-swipe`), SDL pinch events
  (`map-pinch`) and whole notches (`map-notch`) through the SDL queue: a swipe pans in each direction without
  zooming, a pinch of 1.5 zooms in, 0.6 out, 1.1 not at all, a notch still zooms. `tools/mui/tests/trackpad.mui`
  swipes the Options sidebar (Modern and Enhanced) and the inventory tree: down, back up, sideways does nothing,
  a notch still scrolls.
- **Limits.** A swipe whose very first event is a whole number counts as one notch (zooms once on the map). The
  300 ms window means a mouse wheel turned within 300 ms of a trackpad swipe pans once instead of zooming.

## Assumed, James to confirm (batch 10)
0. Reveal whole map is a toggle, not a one-shot, so off restores the explored map.
1. The picture is the game's own `sprites/map` (rule 13), 4xBR for Enhanced and Modern, as stored for Classic.
2. Style grades: Modern keeps most of the blue and green, cooler and with relief; Enhanced is warm parchment with a
   trace of the colour; Classic is the picture as stored.
3. Sunrise Isle, the Dream World and the Silver Seed are below ground (they live in the margins of map 0).
4. The banner and compass show from the start; the margins clear with their overworld neighbours.
5. Below ground, the Avatar shows at the last surface tile with a note; below-ground places and markers show at the
   nearest entrance.
6. `<PATCH>/worldmap_si.png` (stock layout, any size, 1608x1600 recommended) plus an optional
   `<PATCH>/worldmap_si.txt`.

## Automatic points of interest (batch 14)

James (4 Dec): "on the map it should auto update POIs, e.g. Serpent Gates, towns etc." The map now finds its points
of interest in the installed game's own map, so they no longer depend on hand-made `quest_places.txt` rows.

**How it works.** When the map is turned on (at load, or in the Options), `World_map` reads every superchunk of map
0 (the same `Game_map::ensure_chunk_read` the game uses as the Avatar walks, and that Exult Studio's shape search
uses) and hands a list of plain `Scan_object`s (shape, frame, tile, and for teleport eggs the destination) to
`Poi_rules::find` in `quests/worldmap_poi.cc`, which has no game or SDL types (rule 12). The rules come from
`data/si/worldmap_poi_si.txt` (bundled in `exult_si.flx`, `<PATCH>/worldmap_poi_si.txt` replaces it). The file
holds only shape numbers and rules; no Origin map data is shipped. Only the overworld (from `worldmap_si.txt`) is
searched. The found list is kept at the end of `worldmap.dat`, so the scan runs once per game: a restore reads the
cache unless the rules or `worldmap_si.txt` changed (the cache line carries a hash of both).

| Kind (icon, filter) | Rule in `worldmap_poi_si.txt` | Found in Serpent Isle |
|---|---|---|
| Serpent Gate | shape 160 ("serpent gate"), four frames to a gate, grouped within 10 tiles | 13 on the overworld (30 more in the margins: the gates' hub, Sunrise Isle, the Silver Seed; those are below ground and not shown) |
| Town | 200 or more roof pieces (tile, thatch, slate, wood roofs) within 24 tiles of each other; "Settlement" for 60-199 | 5 towns (Monitor, Fawn, Moonshade, Sleeping Bull, Goblin Village) and 4 settlements (Monk Isle, Mad Mage Isle and two unnamed) |
| Shrine | the serpent statue on its pedestal (shapes 305, 724) | 7 |
| Dungeon (way below ground) | teleport eggs from the overworld into a margin block, and cave doors (694); an egg within 20 tiles of a Serpent Gate is the gate's own and is dropped | 50 |
| Dock | a moored ship's mast (199) and gang planks (150, 781) | 6 |
| Point of interest (landmark) | stone circles (634), monoliths (894), ophidian obelisks (812), the Wall of Lights (380, 473, 615) | 21 |

The shape numbers come from the game's own shape names (`get_name()` of every object in a dump of map 0 on the
installed game) and the egg list of batch 10 (`.agents/tasks/world-map/entrances-v3.csv`). The knowledge map
(`sir-ask`) holds no shapes or retail eggs (its README: "Retail eggs: they live in the game's STATIC files, which the
map does not read"), so it had nothing to add. The cloth map's town icons are painted into the picture (`sprites/map`
shape 22): there is no data behind them to read, so towns come from the buildings. `name town X Y R | NAME` rows in
the rules file name the towns the game is known to have.

**Spoiler rule.** A POI shows once the Avatar has come within its radius (16 tiles or more, so entering its chunk is
enough; towns add half their size). The visit is saved as a `place poi:KIND:TX:TY` line of `worldmap.dat`. The Reveal
whole map cheat shows every POI while it is on.

**The mod's say** (`quest_places.txt`, read after the scan):
- a `region` of the same kind, or any region over a found town, stands for the POI (the mod's name and rectangle win;
  Fawn, Moonshade and the other mod towns replace the found ones);
- `poi hide | X | Y | RADIUS` drops every found POI within RADIUS tiles;
- `poi name | X | Y | RADIUS | NAME [| KIND]` renames the nearest found POI within RADIUS (and changes its kind);
- region `kind` takes `gate` and `dock` as well.

Quest markers are unchanged and draw above the POIs.

**Window.** Two new icons (Serpent Gate: two posts under a lintel; dock: an anchor; patch frames 10 and 11 of gumps
shape 256), legend entries from the same kind labels (0x11EB gains "Serpent Gate" and "Dock"), and one filter per
kind, two to a row: Quests, Places, Town, Serpent Gate, Shrine, Dungeon, Dock, Points of interest. Pins are never
filtered.

**Timings** (headless, load 6-13 from other work, not under the bench lock): the scan takes 1.2-1.8 s once per game
(at load with the map on, or when the map is turned on); a restore with the cache takes no scan. First paint of the
window with every POI shown (Reveal whole map on): 24.2 ms on the first opening at 1280x800 Modern (the picture build
included), 4.2 ms at 1720x720 and 960x600 later; budget 40 ms. The hook adds one test per POI (about 100) per chunk
change.

**Tests.** `worldmap_test` (rules parse, grouping, gates in margin blocks left out, the gate's own egg dropped,
names, determinism, cache round trip and refusal, the mod's hide, name and region rules, the bundled file parses);
`tools/mui/tests/worldmap-pois.mui` (on the real game: nothing read while off, one scan, counts per kind, the mod's
hide and rename, hidden until visited, legend and filters, the cache across save and restore, the cheat shows all
103, first paint, shots).

**Known limits.** The two smaller settlements have no name yet (a `name` row or the mod can give one). The scan
reads the whole of map 0 into memory, as Exult Studio's shape search does, and the next save writes those
superchunks back unchanged. A mod that changes the map itself (new u7ifix) keeps an old cache in an existing save
until `worldmap_poi_si.txt` or `worldmap_si.txt` changes. Below-ground gates are not shown at their entrances (30
of them would stack on a few entrances).

## Design

- **Built on what Exult has** (rule 13): the cheat map's picture and mapping, chunks as fog cells, the quest engine
  (`Quest_log`, `Quest_expr`, `Quest_def::current_step`) for the marker rule, the themed window shell and the
  shortcut bar's map item. Nothing stock saves an explored area, so `worldmap.dat` is new; `quests.txt` has no place
  field and its reader rejects unknown keys, so the places live in their own file.
- **Event-driven:** the only game hook is one guarded call per chunk change. No timers; the window paints only when
  something changed and composes the fogged picture again only when `World_map::revision()` moved.
- **Separable passes** (rule 12): `quests/worldmap_store.*` and `quests/worldmap_places.*` have no game or SDL
  types. `compose_fog()` is the per-pixel pass (explicit inputs and output), so it can move to another core or the
  GPU. The minimap (cards/minimap.md) can read the same store later.
- **Styles:** Enhanced and Modern use their themes. In Classic the window opens with the Modern theme, as the game
  doctor does (assumed, James to confirm).

## Assumed, James to confirm


Sight radius 2 chunks; free pins only; markers for known, started and step rows, none for completed or failed;
markers above fog; both games (Black Gate gets fog and pins, no markers without a file); default off; the Classic
style uses the Modern theme.
Batch 9: the style ramps and fog looks above; icon shapes and the 14 reference px size; the Avatar arrow with 4
facings; patch override by shape 256 with no `add_shape` line; camera ease 160 ms; drag only on empty map; wheel steps
one level; centre zooms to 2 when at 1; pins never filtered; the POI filter covers places of kind poi; name thresholds
300/150/80 tiles; the hovered or selected place is always named; the legend lists the kinds in the filtered list plus
You; tracking is a double warning-colour ring; the side column drops parts on short windows; `T` tracks in the
journal; the track toggle on a non-quest row does nothing.

## Timings and checks

The full UI budget and the sanitisers are measured at integration for the batch (tier c). A batch 9 spot check at
1720x720, headless, load average about 6 (not under the bench lock): first paint 15.0 ms Modern and 15.7 ms Enhanced
(whole pass; 4.8 and 2.6 ms of it the UI paint, which includes building the art once), 0 repaints while held (244
frames), 11 repaints for 11 key presses at 8.3-8.6 ms (UI paint 0.6-0.8 ms). Budget: 40 ms first paint, 0 held. Tier a and b results are in the branch's commit messages. Hook cost per chunk change: a 21-cell bit set and
a test against the region rectangles.

## Known limits

- Fog is chunk-sized (softened at the edge); one picture per map. Serpent Isle's map 0 uses the illustrated
  picture; other maps and Black Gate keep the cheat map.
- The margin block edges are good to 1-2 chunks; the entrance list is the retail eggs (the mod's new or retargeted
  eggs are not in it; the last-surface-tile rule covers them while playing).
- Doors and stairs into interiors on the island are on the overworld (the house is drawn on the picture).
- At 320x200 the map is a thin strip and the side column keeps only the list.
- The SI day palette has few blue-greys, so Modern land grades near grey.
- Tracking rings overlap where a quest has several close markers.
- Places and markers are map 0 only for Serpent Isle's data; pins work on any map.
- Live windows: the map opens modal on this base. When `feature/live-windows` is merged, `Mui::open_world_map` gets
  the same non-modal branch the journal has there.
- The mod copies `quest_places.txt` into its data only after this engine is installed.

## What's next

The minimap reads the same store; markers for other maps when the data has them; a layout for 320x200; more
calibration points (Skullcrusher, Spinebreaker, Furnace, the Ice Plains, Claw); the Black Gate geography.
