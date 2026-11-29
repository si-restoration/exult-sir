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

See `.agents/tasks/pm/weather-drops-report.md` for the render budget runs (Monitor street, storm and
snow, night and day, 960x600 and 1146x480, against the installed build).

## Limits and next steps

- Drops are drawn in screen space over everything, as stock; they do not stop at roofs or fall behind
  walls. Splashes land at random rows, not on the ground the drop is over, and also land on roofs.
- Wind is a fixed slant from the setting; it does not yet follow the storm's own cloud drift.
- Snow does not settle.
- Next: tie the slant to the cloud wind when the cloud pass lands; splashes only on ground and water tiles
  (needs a cheap per-pixel ground lookup from the shaded grid).
