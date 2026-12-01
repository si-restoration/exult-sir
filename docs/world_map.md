# World map

A full-screen map of the land the Avatar has explored, with the places visited, the quests the Avatar knows and the
player's own pins. Unexplored land is fogged. Edition feature (`feature/world-map`), off by default.

## What it does

- **Opens full screen** from the `WORLD_MAP` key action (unbound by default) or the floating shortcut bar's map
  button. It fills the whole display (`Mui_window::fills_display()`), with the map in the largest square that fits
  and a list of everything shown at the side.
- **Fog of war.** The map is the game's own cheat-map picture: `<PATCH>/minimaps.vga` (the frame of the current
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
| `<PATCH>/quest_places.txt` | the mod (`mod/serpent_restored/src/quest_places.txt`, branch `content/quest-data`) | documented at the top of that file: place rows `QUEST \| STAGE \| ROLE \| X \| Y \| Z \| MAP \| FIX \| LABEL \| SOURCE [\| HIDE_WHEN]`, `region NAME \| X0 \| Y0 \| X1 \| Y1 \| CX \| CY \| SOURCE`, `unplaced QUEST \| WHAT \| WHY`. A bad line is reported on stderr as `quest_places.txt:LINE: message` and skipped. Missing file: no markers and no places, fog and pins still work. |
| `<GAMEDAT>/worldmap.dat` | the engine, in the save | text: `worldmap 1`, then `map N <hex>` (the 192x192 bit grid, 4608 bytes as 9216 hex digits, only for maps with something revealed), `place NAME`, `pin MAP TX TY LABEL`. Unknown lines are reported and skipped. |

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
Strings 0x11D0-0x11E5 of `data/exultmsg.txt`, registry section 18 (block 0x11D0-0x11EF).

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

## Timings and checks

The UI budget (first paint, repaints while held) and the sanitisers are measured at integration for the batch
(tier c). Tier a and b results are in the branch's commit messages. Hook cost per chunk change: a 21-cell bit set and
a test against the region rectangles.

## Known limits

- Fog is chunk-sized; one picture per map; the map picture is small (196x196) and drawn scaled.
- Places and markers are map 0 only for Serpent Isle's data; pins work on any map.
- Live windows: the map opens modal on this base. When `feature/live-windows` is merged, `Mui::open_world_map` gets
  the same non-modal branch the journal has there.
- The mod copies `quest_places.txt` into its data only after this engine is installed.

## What's next

The minimap reads the same store; zoom and pan if the picture proves too small; markers for other maps when the
data has them.
