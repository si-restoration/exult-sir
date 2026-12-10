# Roof map weather
Branch `feature/relit-session-a` (session A, R1). Card: `.agents/tasks/pm/cards/relit-roof-map.md`. Registry block: `docs/sir/registry.md` section 26 (ids 0x1300-0x130F).
Rain and snow stay off tiles under a roof or inside a building and thin out near its edge. The option is off by default. With it off, and with no environment grid, nothing is computed and the drops are stock.
## How it works
- The environment foundation (`docs/environment.md`) already classifies every grid column as sheltered or open (`Environment::shelter`, `roof_rect`) from the roof and floor flags of the shapes. This feature is a consumer of that map and adds no map of its own.
- `Environment_core::Drop_shown(shelter, key)` is a pure function. It takes the 8-bit shelter of a tile (0 open, 255 fully sheltered) and a per-drop key, mixes the key with the murmur3 finaliser, and shows the drop when the low 8 bits of the result are at least the shelter. Shelter 0 shows every drop, 255 hides every drop, and in between the share of drops shown falls in a straight line, so the edge of a roof fades out over `fade_tiles` instead of cutting.
- The key is the drop's index, which is stable for the drop's whole life. A drop therefore never flickers between shown and hidden, and the result is the same on every run.
- `Environment_core::Drop_tile` turns the drop's pixel position into a tile (pixel / 8, floor division, lift 0).
- In `effects.cc` the `Rain_effect` paint builds one `Roof_view` per paint (`Environment::roof_rect` over the scroll position, view width / 8 + 2 by height / 8 + 2 tiles). It does this only for rain and snow drops (not lamp-lit drops), only when the weather is not type 3, and only when `Environment::weather_wanted()` is true. Both drop paths ask the view: the larger-drops path (`paint_field`, before the stamp, so the splash is skipped as well) and the stock `do_drop.paint` loop.
- With the option off the cost is one bool test per paint, an empty vector and no per-drop work.
- `Environment::wanted()` is true when either the environment option or this option is on, so turning this option on starts the grid. The grid starts with the game if it was off, so the Options help says so. Turning the option on or off in Options calls `Environment::refresh_config()`.
## Data and settings
No new data file. Roofs come from what Exult already has: the roof shape flags of upstream's `shape_info.txt` (#1017, editable in Exult Studio) and our `shaded_grid.txt` `roof_shapes` and `floor_shapes` rows (`<STATIC>` or `<PATCH>`), which the occlusion grid reads. Fixing a wrong roof means editing those rows, and shaded light and the environment features share the fix. This follows engineering-policy rule 13: the existing mechanism does the job, so no second roof layer and no shape number in C++.
| Config key | Default | Meaning |
|---|---|---|
| `config/video/roof_map/weather` | no | Keep rain and snow off sheltered tiles. |
Options row "Weather stops at roofs" (0x1300 label, 0x1301 help), graphics / weather, Medium preset off, High and Ultra on (CPU cost).
## Checks
- `environment_test`: `Drop_shown` extremes, a share of 45-55% at shelter 128 over 10000 keys, monotonic in shelter, deterministic; `Drop_tile`.
- `tools/mui/tests/roof-weather-run.sh` (headless, Serpent Isle): the no-data, second no-data and off runs test 0 drops and build 0 roof views (6 of 6 checks); the on run hides and shows drops in both rain and snow. The clear-weather twins differ by about 90 pixels (water shimmer), under the limit of 1440.
- `env-roof-LABEL.png` from the environment dump (green sheltered, red open, blue the avatar) was used to check the floor pieces in Monitor, Fawn, Moonshade, a cave, Trinsic, Britain and Minoc. Every house roof seen covers a green footprint, open streets and courtyards are red, and a cave ceiling is green. No missed roof was found, so no data rows were added.
## Timings
Not measured as a frame budget yet; the per-paint cost with the option on is one `roof_rect` build and one table lookup per drop, with nothing allocated while it is off. The bench at integration (verify-a) records the numbers.
## Known limits
- The map is per column, not per lift, and drops are tested at lift 0 only.
- The map is by ground footprint, while a roof at lift L is drawn L/2 tiles up and to the left. Near the top-left edge of a roof a few drops still show over the drawn roof, and the hidden band sits partly over the front wall. This matches where rain meets the ground under the roof.
- The edge fade blurs both ways, so tiles just inside a roof edge are partly open: rain thins in over `fade_tiles` (3) on both sides of the wall.
- With the avatar inside a building, the game still hides all drops, as stock does. This feature only adds the outside view of a building.
- Rain only falls while the world runs; the headless test has to unpause it.
## What is next
Drop splashes and snow settling per tile, and weather sounds that follow the same map, could use the same `Drop_shown` test.
## Inspiration
The idea comes from the public description of Britannia Relit; design here is from that description plus Exult's own data and our shaded-light grid. No Relit code, data tables or LUT files were read or used.
