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
- Cost at 960x600, Trinsic, 01:00, day 5, James's light settings, animation fps 20, `EXULT_SHADED_TIMING`, machine load 2-5 (not quiet), 2 runs each. Full-paint light pass / average over every light pass:

| | 8 threads | 1 thread |
|---|---|---|
| off | 1.2-3.2 / 0.19-0.84 ms | 4.7-13.7 / 0.5-2.9 ms |
| moons, shadows | 7.4-8.6 / 0.96-2.1 ms | 31-34 / 3.8-10.3 ms |
| moons, no shadows | 5.2-5.5 / 0.66-0.94 ms | 23-26 / 4.4-7.4 ms |

  In runs where the random weather stayed clear, the levels were kept on 76-108 of about 85-125 paints. Where it brought clouds, every paint relit the whole view, as on any cloudy night (the 2.1 ms and 10.3 ms averages). A full paint still costs about 5 times the moonless one, because moonlight reaches every pixel, so the exponent, tint and shadow terms that a moonless night skips now run everywhere. At 1720x720 (8 threads): full paint 13.3 ms against 5.4 ms off, average over every pass 1.6 ms against 1.7 ms. Night-walk was not measured.
- The main-loop frame counter (`SHOWN-TIMING`) cannot be read in Black Gate with the current kit: the new game's opening conversation is modal, so the run ends by the autotest watchdog and the counter never reports. The bench kit's four scenes are Serpent Isle, where the moons are off (stock). The frame budget for this feature needs a Black Gate scene past the opening.
## Known limits
- Only one moon casts shadows at a time.
- The phase changes at midnight, not smoothly.
- The Felucca-only fill shot was not taken.
- Serpent Isle has no moons data.
## What is next
Cut the cost (above), a moon sprite in the sky, water glints from `Moons::State`, and tide or climate hooks.
## Inspiration
The idea comes from the public description of Britannia Relit; design here is from that description plus Exult's own data and our shaded-light grid. No Relit code, data tables or LUT files were read or used.
