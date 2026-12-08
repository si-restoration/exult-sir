# Environment foundation

Branch `feature/environment-foundation`. Card: `.agents/tasks/pm/cards/environment-foundation.md` (the SIR project's own repository). Registry: `docs/sir/registry.md` section 22.

## What it is

Five shared pieces of data and read-only queries that later effects (weather marks, winter, caves, fog in rooms, dust in windows, glow and materials) use. By itself it draws nothing. Off by default.

| Piece | Query | Source |
|---|---|---|
| Roof map | `Environment::columns(tx, ty)`, `sheltered`, `shelter` (0 to 255 with fade), `roof_rect` | the occlusion grid's cells (`shadedgrid.h`) |
| Region table | `region_at(tx, ty, hour)` | `<PATCH>/environment.txt` rows `region` |
| Window list | `windows_in(tx, ty, w, h)` | rows `window` |
| Material classes | `material_of(shape, frame)`, `material_at(tx, ty)` | rows `material` |
| Weather state | `weather()` gives snow cover, wetness, wind, rain, snow and fog flags | the running weather effects and the weather drops' `wind` setting |

The parsing, the column classification, the fade and the weather integrator are in `environment_core.{h,cc}` (no SDL, no game files), tested alone by `environment_test.cc` (`make check`). `environment.{h,cc}` is the game side. The core's per-tile work takes plain arrays and gives plain arrays, so it can be split across cores or moved to a GPU pass later.

## Inspiration and clean room

The idea of a shared "sheltered" mask that rain, fog and sunlight read, faded over a few tiles at the walls, comes from the public description of Britannia Relit (an Exult-based total graphics overhaul). The design here is from that public description plus Exult's own data and our own shaded-light grid. No Relit code, data tables or assets were read or used.

## How it works

**Roof map.** When the option is on, the occlusion grid runs (it already knows every object's 3D box, whether or not a roof is currently hidden). A column of grid cells is classified:

- `col_roof`: a covering cell (opacity 128 or more) carrying the grid's roof or floor flag. Those flags come from the `roof_shapes` and `floor_shapes` rows of `shaded_grid.txt` (built in per game, patch override). No second roof list was made.
- `col_ceiling`: a covering solid cell at lift 2 or higher with a clear cell somewhere under it (a porch, an arch, rock over a passage).
- `col_canopy`: a tree crown. Shade, not shelter.

Sheltered means roof or ceiling. The fade is a box blur of `fade_tiles` radius over the sheltered tiles, so weather can thin out over a few tiles at a wall instead of stopping dead. The map is rebuilt when the grid's generation number changes, on the first query after that. It is per column (a viewer on the ground), not per lift.

**Region table.** Rectangles of tiles on a map, each with a name and optional game hours (`20-6` wraps midnight). First matching row wins. This is the lookup that emitters and colour looks will select by.

**Window list.** Shape and frame rows with facing, colour and strength. `windows_in` scans the chunks of a tile rectangle and returns the matching objects with their tile and lift.

**Material classes.** `stone, mud, wood, snow, water, grass, roof, leaves, glass, person, sand, ice, metal`. Ground shapes and objects use the same rows. `material_at` takes the highest listed object on the tile, else the ground shape. It scans a chunk's objects, so it is for sparse queries; the glow and materials card will add a per-chunk buffer and the per-pixel glow mask to the same table.

**Weather state.** One owner. It reads the running effects (`Effects_manager::get_shaded_weather`) at most every 100 ms and integrates snow cover and wetness at the rates of the data file: snow builds while it snows and melts otherwise (twice as fast in rain); wetness builds in rain and dries otherwise. Wind is the weather drops' `wind` setting in percent (100 is stock). Limits: the state is time-integrated on read with the inputs held constant since the previous read, so a consumer should read it at least every few seconds; it is real time, not game time; it is not saved (the weather-in-saves block restores the effects, and the state rebuilds from them).

## Data file

`<PATCH>/environment.txt`, read only when the option is on. The format is at the top of `environment_core.h`. A bad line ignores the whole file and prints one line (`ENVIRONMENT: <PATCH>/environment.txt ignored, line N: why`). There is no bundled per-game table yet; the first consumer adds one. Frames are taken as `frame & 31`, the convention of `shaded_grid.txt`.

Why a new file (rule 13): `shape_info.txt` sections hold per-shape facts, which fits windows and materials, but not tile rectangles, and a new section means edits to upstream's parser and Studio. `zoom_regions.txt` and `quest_places.txt` are other features' formats. One small patch file keeps the first version in our own files; its `shape frame` keys match `shaded_grid.txt`, so moving windows and materials into a `shape_info.txt` section later is a data conversion.

## Config keys

No Options rows (the options reorganisation's settings manifest will list them). In `data/mui_config_keys.txt`:

| Key | Default | Meaning |
|---|---|---|
| `config/video/environment/enabled` | no | Turns on the grid and the tables. Read at start. |
| `config/video/environment/fade_tiles` | -1 | 0 to 8 overrides the data file's fade width; -1 uses the file (3 if none). |
| `config/video/environment/dump_dir` | empty | Debug only. A folder for the text dumps that a headless script writes with `env-dump`. |

## Debug dump and tests

`env-dump LABEL` (a Mui_selftest step) writes `<dump_dir>/env-LABEL.txt`: avatar tile, region, weather, counts, the roof map around the avatar (`#` roof, `=` ceiling, `t` canopy, `.` open), the shelter with its fade, the material map, counts, the commonest ground shapes with their class (to write a table from), and the windows in view. Other steps: `expect-env`, `expect-env-roof`, `expect-env-region`, `expect-env-material`, `env-weather`, `expect-env-weather`, `expect-env-level`.

`tools/mui/tests/environment-run.sh` runs `environment.mui` with the option off and no data, again as a noise control, off with data, and on with data, and compares the pictures; then `environment-checks.mui` (the tables at real places in Fawn, Monitor and Moonshade and in a cave, and the weather state). It refuses to run unless `SDL_VIDEO_DRIVER=dummy` and the binary is a build-tree path. Water shimmer and sparkles run on real time, so two stock runs differ by up to about 800 pixels of 576,000; a run passes within 0.25% (1440 pixels), and the control shows the noise of the day.

## Cost

Per tile, on grid changes, not per frame and not per pixel. Measured with the debug dump: a rebuild of the 112x96 column grid of a 960x600 view takes 0.25 to 0.84 ms (Release, once per grid change). With the option off, nothing is allocated or hooked; the grid creation reads one config value.

## Known limits and next

- Per column, not per lift: a viewer upstairs sees the map of the ground.
- Roofs made of floor pieces: only what `shaded_grid.txt` marks as roof or floor.
- Dungeon rock tops with clear space under them read as ceiling; caves need the cave card's own treatment.
- `canopy_shapes` has no rows in the built-in tables, so canopy never shows yet.
- `material_at` scans objects; a per-chunk buffer is next, with the glow mask.
- No bundled tables; the first consumers (weather marks, winter, fog in rooms) add them.
