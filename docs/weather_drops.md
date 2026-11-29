# Larger rain and snow

Branch `feature/weather-drops`. Options: Lighting & Shadows > Weather, after "Lit rain and snow".

## What it does

Exult draws rain and snow as single pixels of the game's own sprites (`sprites.vga` shape 0: frames 3-6
are rain, one blue pixel each; 13-20 are snow, one grey pixel each). They fall 6 game pixels down and 6
right per 100 ms tick (snow 1 and 1), 200 at most, at the game's resolution. The scaler then enlarges the
whole picture, so a drop is never more than a few screen pixels. The limit is the drawing code, not the art.

With the option above Classic, the same effect (`Rain_effect` in `effects.cc`) hands its drops to a
separate pass, `Weather_drops::Field` (`weatherdrops.h`, `weatherdrops.cc`):

- **Size.** Classic is the game's drops. Larger: rain is a streak of 3-14 pixels along the fall, brightest
  at the head and dimmer to the tail (frames 6 down to 3); snow is a five-pixel cross with a slight sway.
  Large: the rain streak is longer and two pixels thick for its first half; flakes are 13 pixels with a dim
  rim and sway further.
- **Density**, 25-300% of the game's number (up to 600 drops).
- **Fall speed**, 25-300%. The rain tail grows with speed, so a downpour streaks and a drizzle dots.
- **Wind slant**, 0-200% of the game's sideways drift. 0 falls straight down.
- **Splashes** (rain, Larger and Large only): a drop lands at a random row of the lower three quarters
  of the view and leaves a ring that widens for three ticks and dims.

Every pixel of a drop is still one of the game's own sprite pixels, painted with `ShapeID::paint_shape`
inside `Shaded_light::begin_particles` / `end_particles`. So shaded light marks them in its particle mask
and lights them as before: lamp light, lightning and the sun reach the larger drops the same way.

## Why this design

- The pass is pure logic with explicit inputs (settings, view rectangle, drop count) and outputs (drop
  positions and per-drop stamps). It has no game state, SDL or config inside (policy rule 12), so it can be
  split across cores or moved to a GPU pass later. The unit test builds it on its own.
- It runs on the effect's existing 100 ms tick. Painting is per frame as before; no polling is added.
- Using the game's own drop pixels keeps the palette, the night and lightning palettes, translucency and
  shaded light's particle marking unchanged. No new art or data file.
- The field has its own random generator (xorshift), so it does not change the game's `rand()` sequence
  when it is on.

## Stock unchanged

`Settings::is_stock()` is true at Classic with density, speed and wind at 100. Then `Rain_effect` runs
its original `move` and `paint` loops, with nothing else called. Splashes alone (at Classic) also keep
the stock drops. Proof: `.agents/tasks/weather-drops/proof.sh` (headless shots under a virtual clock,
byte-compared with the base build).

## Config keys

| Key | Values | Default |
|---|---|---|
| `config/video/weather_drops/size` | classic, larger, large | classic |
| `config/video/weather_drops/density` | 25..300 (%) | 100 |
| `config/video/weather_drops/speed` | 25..300 (%) | 100 |
| `config/video/weather_drops/wind` | 0..200 (%) | 100 |
| `config/video/weather_drops/splashes` | yes, no | no |

Read once, and again when the Options window applies a change (`reload_weather_drop_settings()`).
`EXULT_WEATHER_DROPS="size=large,density=150,speed=100,wind=100,splashes=1"` overrides them for headless
comparison runs; `EXULT_WEATHER_DROPS_LOG=1` prints the settings in use.

Strings 0x1120-0x112C (registry block 0x1120-0x113F, `docs/sir/registry.md` on `feature/sir-docs`).

## Tests

- `make check`: `weatherdrops_test` (stamps stay inside the dirty reach, frames stay rain or snow
  pixels, motion matches stock at 100%, same seed gives the same drops, drops stay near the view,
  splashes only with the option).
- `tools/mui/tests/weather-drops.mui`: the rows exist in Lighting & Shadows > Weather, default to the
  game's drops, write their keys at once, and Revert puts them back.

## Timings

Render budget (policy rule 9, render features), 30 s headless runs with all shown frames counted, Monitor
street (1040, 2580), James's lighting settings, fps 20, interleaved builds, 3 runs per cell, median of
runs. Mean / p50 / p95 of shown frames in ms. "Installed" is the installed binary (batch 2, 59942160b).

| 960x600, default threads | installed | Classic | Larger | Large + splashes |
|---|---|---|---|---|
| storm, night | 8.8 / 7.4 / 18.4 | 8.5 / 8.0 / 16.1 | 9.9 / 10.3 / 19.5 | 8.7 / 6.8 / 16.5 |
| snow, night | 8.8 / 6.6 / 23.3 | 8.6 / 6.6 / 22.2 | 8.7 / 6.8 / 21.3 | 8.8 / 6.8 / 21.1 |
| storm, day | 8.5 / 6.9 / 14.5 | 9.0 / 7.7 / 15.0 | 9.4 / 8.2 / 15.5 | 8.3 / 6.1 / 14.3 |
| snow, day | 7.5 / 5.9 / 16.6 | 7.5 / 5.4 / 15.5 | 7.9 / 5.6 / 17.0 | 8.7 / 6.9 / 17.5 |

1 thread at 960x600 (installed / Large): storm night 21.3 / 23.7 / 37.8 against 18.1 / 14.8 / 35.2; storm
day 23.6 / 27.6 / 43.4 against 29.7 / 36.6 / 45.1. 1146x480 (installed / Large): storm night 9.1 / 6.6 /
18.7 against 10.0 / 10.5 / 19.3; storm day 9.4 / 9.4 / 14.4 against 9.1 / 8.2 / 14.6.

- Painting the drops costs about 12 us a paint at Large (timed in the effect's paint).
- The frame time is set by how much of the screen is relit. Drops whose clipped rectangle was empty still
  widened the dirty area, which doubled the full repaints; the field now dirties only each drop's own box at
  its old and new place on each tick.
- p95 is within 25 ms (1 thread: 50 ms) everywhere. The frame times are two clusters (partial and full
  repaints), so p50 jumps between them with the number of lightning flashes, which is random per run: the
  installed build itself is at 9.4 ms p50 at 1146x480 by day. The Larger storm at night is the one cell above
  8 ms p50 against an installed build at 7.4.
- Machine load was 3 to 19 during the runs (another workflow's sanitiser build), so the quiet-machine
  condition was not met; tier (c) at integration measures it again.

## Limits and next steps

- Drops are drawn in screen space over everything, as stock; they do not stop at roofs or fall behind
  walls. Splashes land at random rows, not on the ground the drop is over, and also land on roofs.
- Wind is a fixed slant from the setting; it does not yet follow the storm's own cloud drift.
- Snow does not settle.
- Next: tie the slant to the cloud wind when the cloud pass lands; splashes only on ground and water tiles
  (needs a cheap per-pixel ground lookup from the shaded grid).
