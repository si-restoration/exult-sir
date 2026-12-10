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
The per-paint cost with the option on is one `roof_rect` build and one table lookup per drop, with nothing allocated while it is off. The measured numbers are below.
## Render budget, verify-a (11 Dec, bench lock, headless, not a quiet Mac: load 2-10)
Binaries: stock is the batch 20 build (f7ffd5370), new is this branch at 6a361a0ec. Four standard scenes plus Fawn by day in rain, 20 s each, James's light settings, animation fps 20, scale 1, 3 runs per cell at 960x600 and 1 at 1146x480, default threads and 1 thread. Configs: `off` (defaults), `nodata` (look file missing, moons on with no moons data), `allon` (roof weather, teal_orange, moons), `roof` (roof weather only, rain scene). Medians of the per-scene differences against stock; CPU is user+sys per run (the loop runs flat out, so it is also per shown frame, which varies with n):
| size / threads | config | p50 | p95 | CPU per run | CPU per shown frame |
|---|---|---|---|---|---|
| 960x600 default | off | -0.97 ms | -0.2 ms | -6.9% | +4.3% |
| 960x600 default | nodata | -0.13 ms | -0.2 ms | +1.4% | +1.1% |
| 960x600 default | allon | +0.17 ms | +0.1 ms | +5.0% | +7.8% |
| 1146x480 default | off | +0.23 ms | -0.1 ms | +3.3% | +5.4% |
| 1146x480 default | nodata | -0.13 ms | +0.6 ms | +5.3% | +1.1% |
| 1146x480 default | allon | +0.35 ms | +1.2 ms | +7.4% | +8.7% |
| 960x600 1 thread (1 run) | off / nodata / allon | +1.1 / +0.2 / +0.9 ms | +2.0 / +1.9 / +2.1 ms | -2.2 / -0.9 / +4.5% | +5.1 / +5.8 / +8.8% |
| 1146x480 1 thread (1 run) | off / nodata / allon | +0.6 / +0.05 / +2.9 ms | +1.1 / +1.4 / +2.7 ms | +5.0 / +4.4 / +7.4% | +5.1 / +2.6 / +8.8% |
The machine was loaded, so the noise is large: the same stock build moved from 8.0 to 7.0 ms p50 and from 8.3 to 6.3 s CPU between two rounds of one cell. Off and no-data differences are inside that noise and have no sign. Roof weather alone in rain: p50 9.2 ms against stock 10.5 (960x600 default), CPU -5.6%. p95 is report-only here. A paired check on Black Gate at night (6 alternating stock / off pairs, 960x600, default threads): still p50 7.02 vs 6.71 ms, CPU 7.44 vs 5.77 s; walk p50 6.97 vs 6.95 ms, CPU 7.56 vs 7.98 s. So off is stock. Raw rows and logs: `/tmp/relit-session-a-run/bench/` (matrix-all.txt, bg-out.txt, ab-out.txt).

## Sanitisers, verify-a (11 Dec)
Builds of this branch at 6a361a0ec in separate worktrees, configured with `tools/sir/configure-worktree.sh --asan` (clang -O1 `-fsanitize=address,undefined`) and, for TSan, the same script with `CFLAGS/CXXFLAGS=-g -O1 -fsanitize=thread` and `LDFLAGS=-fsanitize=thread`. Headless (`SDL_VIDEO_DRIVER=dummy`), run through `/tmp/relit-session-a-run/bench/san.sh asan|tsan`: the five Serpent Isle bench scenes (night still, night walk, day street, fight, rain at Fawn) with roof weather, teal_orange and moons all on (light threads = 8), the Black Gate moons night scene, still and walk, `tools/mui/tests/roof-weather-run.sh`, `tests/sir/lut_test.sh` and `tests/sir/moons_test.sh`.
- ASan+UBSan: 0 AddressSanitizer reports, 0 `runtime error` lines in every log. All scenes PASS; roof-weather-run and moons_test pass. lut_test had 2 FAIL lines, both colour-sharing noise checks (strength 0 against none at 23:00, and the broken .cube against none): a slow -O1 sanitiser run draws a different frame. The same test in the optimised build passes in full (46 PASS, no FAIL).
- TSan: 0 `ThreadSanitizer` warnings in every log. Same scenes PASS. In lut_test two 23:00 runs were killed by the 46 s backstop (TSan is slow), so its table comparison for that hour could not run.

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
