# Moons (Black Gate)
Branch `feature/relit-session-a` (session A, R3). Card: `.agents/tasks/pm/cards/relit-moons.md`. Registry block: `docs/sir/registry.md` section 26 (ids 0x1320-0x132F).
Trammel and Felucca light the night by their phase and their place in the sky, and cast shadows. Black Gate only: Serpent Isle ships no moons data, so it is stock. The option is off by default. Shaded light has to be on.
## How it works
- `moons_core.{h,cc}` is pure: parse `moons.txt`, find a moon's phase from the game day, and its position from the hour and minute. Nothing is saved: it is all worked out from the clock.
- Phase: with `c = (day + offset) / cycle`, `phase = floor(frac(c) * phases)`. It changes at midnight. Phase 0 is new and `phases / 2` is full. Illumination is `(1 - cos(2 pi phase / phases)) / 2`, 0 at new and 1 at full.
- Position: a full moon is highest at `full_transit` (hour 1); its transit hour moves by 24 hours times the phase fraction away from full, so a new moon is highest at 13:00 and a quarter moon in the evening or morning. Each moon is up for `arc` hours (12) and its elevation follows the sun's curve (0.17 + 0.71 times the sine of its hour angle). The direction turns by the moon's `tilt`.
- `Moons::Moon_state` (phase, illumination, transit hour, up, direction, elevation) is what the light pass reads. It is also what glints on water or a night climate could read later.
- The brighter moon (illumination times strength) is traced through the unchanged `Shaded_sun_term`, with the sun's parameters made 1 and its own ceilings (rebuilt once per game minute). It casts the shadows. The dimmer moon adds untraced fill at half its share. So at most one moon casts shadows at a time. This is the brighter-casts rule.
- Moonlight joins the light pass sum and tint like a lamp. It is night only (scaled by 1 minus the sun's fade, read from the same `Sun_up_at` curve the sun's clock uses, so the two cannot drift apart), so it hands over to the sun without a jump: the moon level changes by about 0.0016 per game minute at 18:55, 19:30 and 20:00. The overcast palette removes the moons fully, rain leaves 30% and fog 15%.
- Moons also work with the sun option off: they use their own night gate from the clock's sun times (06:00 to 20:00).
- Moon colour reads silver against the blue night palette: the blue channel rises (mean 17.2 to 23.7) but red rises more, so the blue to red ratio falls.
- Off or no data: no file read, no moon pass, no allocation, and `weather_active` is not forced.
- With only the moons in the weather pass (no clouds, fog, flash, rain, snow or sun), the light levels are kept where nothing changed, as on a night without weather. The levels key carries the game minute, the moon strengths after the weather, which moon is traced and the shadows option, so a change to any of them relights in full.
## Data
`data/bg/moons.txt` ships in `exult.flx` (`EXULT_BG_FLX_MOONS_TXT`). A mod replaces it with `<PATCH>/moons.txt`, with no rebuild.
```
moon NAME CYCLE_DAYS OFFSET_DAYS PHASES STRENGTH R G B TILT
full_transit HOUR
arc HOURS
```
Shipped: `moon Trammel 9 0 8 100 190 205 255 0` and `moon Felucca 14 0 8 80 255 225 170 25`. A bad line ignores the whole file and prints `MOONS: ... ignored, line N: why`.
The cycle length is a data choice. The lore gives Trammel 8 phases in 9 days and Felucca 8 phases in 14, and some readings say 28 days. The shipped cycles are 9 and 14 days; change them in `moons.txt` if you read it another way. Gain constants (full Trammel adds 0.30, fill share 0.5) are tuning, kept in `shadedlight.cc`.
## Settings
| Config key | Default | Meaning |
|---|---|---|
| `config/video/moons/enabled` | no | Moonlight on. |
| `config/video/moons/shadows` | yes | Moonlight casts shadows; off is fill only. |
Options rows "Moons" (0x1320, 0x1321) and "Moon shadows" (0x1322, 0x1323), graphics / light and shadows, shown in Black Gate only. No preset sets them. Test hooks: `EXULT_MOONS`, `EXULT_MOONS_SHADOWS`, `EXULT_MOONS_WEATHER=rain|overcast|fog`, `EXULT_SHADED_DAY`.
## Checks and timings
- `moons_test` (`make check`): parse, phases over the cycles, positions, bad files.
- `tests/sir/moons_test.sh [BASE_EXULT]`: shots at night in Trinsic: Trammel full (day 5, 01:00), quarter (day 3, 21:00), crescent (day 2, 20:00), double new moon (day 0, 01:00), moons off, no shadows, rain and overcast. The option off leaves no moon line in the dump. With a base build it runs two shots of each build with the option off: the best pair across the builds must share as many colours as the worse pair within one build (clouds are random and people walk, so runs of one build differ too), and the colour tables in the dump (ramp, remap and colour LUT levels) must be identical. Against f7ffd5370: cross best 0.9998, within 0.9993, tables identical (66 lines); all checks pass.
- The `SHADED-WEATHER` self-test rows for moons (open, wall shadow, under roof) pass and the sun rows are unchanged.
- Kept levels checked with `EXULT_SHADED_VERIFY` (Trinsic, 01:00, full Trammel, shadows on): 196 paints compared with a full relight, 0 bad pixels, 184 of them kept levels.
- The moon's trace takes the sun's exact open-sky shortcut: `build_sun_near` runs over the moon's ceilings when they are rebuilt, so a point with nothing near that can shade it skips the blends. `EXULT_SHADED_VERIFY` compares the shortcut with the plain loops (moon included): 0 bad pixels. The pictures are unchanged (moons_test full-moon luma 21.543 against 21.541).
- Frame budget, Black Gate night bench: Trinsic 946,1760, 01:00, day 5 (full Trammel), a new game with `skip_intro` (so the opening conversation, which is modal, does not run), James's live light settings (brightness 150, radius 160, ambient 100, softness 90, tint 0), animation fps 20, scale 1, `SHOWN-TIMING` over 20 s, bench lock, load 1.8-4.9. Still, walk (the Avatar hops a tile at a time round a block, so the view scrolls) and walk with the weather egg's clouds cleared. Two runs per cell; ranges over the scenes, p50 / p95 ms:

| size | threads | moons off | moons on (shadows) | budget |
|---|---|---|---|---|
| 960x600 | default | 6.9-8.6 / 16.7-23.3 | 7.5-11.5 / 19.3-22.9 | 8 / 25 |
| 960x600 | 1 | p95 13.0-25.0 | p95 23.4-45.4 | p95 50 |
| 1146x480 | default | 5.4-9.4 / 14.5-21.6 | 8.0-10.4 / 18.2-20.7 | 8 / 25 |
| 1146x480 | 1 | p95 16.9-27.8 | p95 34.0-42.3 | p95 50 |

  The p95 limits hold. The p50 limit at default threads is missed with the moons off as well (6 of the 12 moons-off cells at default threads are over 8 ms): that is the shaded light's own cost at these settings in Black Gate, and the moons add about 0.5 ms to it (median of the 12 paired cells). Full-paint light pass at 1 thread: 28-33 ms with moons against 5-7 ms off (14-17 ms off when the egg's clouds came); before the shortcut it was 37 ms, and 1-thread walk p95 was 47.5-51.7 ms. Moonlight reaches every pixel, so the exponent, tint and colour work that a moonless night skips runs everywhere; with only the moons in the weather pass, unchanged levels are kept (see above).
## Known limits
- Only one moon casts shadows at a time.
- The phase changes at midnight, not smoothly.
- The Felucca-only fill shot was not taken.
- Serpent Isle has no moons data.
## What is next
Cut the cost (above), a moon sprite in the sky, water glints from `Moons::State`, and tide or climate hooks.
## Inspiration
The idea comes from the public description of Britannia Relit; design here is from that description plus Exult's own data and our shaded-light grid. No Relit code, data tables or LUT files were read or used.
