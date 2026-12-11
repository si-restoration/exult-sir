# Seasons (Serpent Isle)
Branch `feature/seasons`. Card: `.agents/tasks/pm/cards/relit-climate.md` ("Moved up and approved", James, 9 Dec). Registry block: `docs/sir/registry.md` section 27 (ids 0x1330-0x133F).
Four seasons of about 30 game days each. Fields and trees change colour through a per-season colour look, with no new art. The frozen north above the climate line stays wintry all year and is only milder in summer. The option is off by default; off, the game is stock. Serpent Isle only (Black Gate ships no data).
## What Exult already had (rule 13)
- `gameclk.cc` keeps day, hour and minute and calls a once-a-minute step. Seasons hook that step; they add no clock of their own.
- Weather eggs set rain, snow, fog and cloud through `Game_clock::set_overcast/set_fog` and the effects. Seasons never touch them (the card says eggs stay as they are); later weather marks and particles read the season instead.
- The weather state (`Environment::weather`, `Environment_core::Weather_state`) is the API weather consumers read. The season, day of year and temperature are added to it.
- Colour looks (`Lut_look`, `docs/lut_looks.md`) already grade the world. Seasons hand them a look name and strength. No second grading path.
- Data pattern: a bundled file per game with `<PATCH>` override, as `moons.txt`. A settings-manifest row with preset values, as the other effects.
## How it works
- `seasons_core.{h,cc}` is pure: parse `seasons.txt`, day of year, season, temperature, north test, look choice.
- Day of year `= (day + start_day) mod (4 * season_days)`. Season `= day_of_year / season_days` (spring, summer, autumn, winter). Nothing is saved.
- Temperature (Celsius): a cosine ease between the season means (set in the middle of each season, wrapping winter to spring) plus a daily swing, coldest at 04:00, warmest at 16:00.
- The climate line is a polyline of `line X Y` points on map 0 (straight between points, flat beyond). A tile with `y` on or above the line is the frozen north. The shipped line is James's cyan line from the 8 Dec marked map (`~/Desktop/SIR/map-marking/marked-registered/`, pixel value 16 and over), 1 pixel per tile, simplified to 30 points within 8 tiles of the marked edge.
- In the north the place's season (`climate_season`) is winter all year, with the winter temperatures and look. `north_strength` gives the share of the winter look it keeps in each calendar season (shipped 85, 45, 85, 100), so summer is milder. The south and the cities cycle.
- `Season_system` (`seasons.{h,cc}`) works the state out once per game minute (the clock's step) from the clock and the Avatar's tile. When the look changes it calls `Lut_look::set_season_grade`. A look the player chose in Options wins; with none, the season's look shows; strength 0 means none. The four bundled looks (`season_spring`, `season_summer`, `season_autumn`, `season_winter`) are written by `tools/sir/make-luts.py` from plain colour maths: greens are lifted, deepened, turned to gold and rust, or greyed and cooled. Only the world is graded, never windows. Shaded light and colour must be on for the grade to show (as for any look).
- Off the world map (any map other than 0) there is no look and the north test is false.
## Weather-state API
`Environment::weather()` returns `Weather_state` with new fields: `season` (0 spring, 1 summer, 2 autumn, 3 winter, -1 none), `climate_season` (the place's), `day_of_year`, `temperature` (Celsius) and `frozen_north`. They are filled from the cached state: no work per call. With the option off they are -1, 0 and false, and the environment option need not be on. `Seasons::At` gives the same for any tile and time.
## Data: `seasons.txt`
Bundled in `exult_si.flx`; `<PATCH>/seasons.txt` replaces it. Read only while the option is on. A bad line ignores the whole file with `SEASONS: ignored, line N: why`.
```
season_days N                 # default 30; a year is four seasons
start_day N                   # day of the year of game day 0 (0 = first day of spring)
swing DEGREES                 # warmest minus coldest hour
temp south|north A B C D      # spring, summer, autumn, winter means
north_strength A B C D        # per cent of the winter look the north keeps in each season
grade SEASON LOOK [PERCENT]   # colour look per season (bundled name or <PATCH>/luts/NAME.cube)
line X Y                      # climate line points, X rising
```
## Settings
| Config key | Default | Meaning |
|---|---|---|
| `config/video/seasons/enabled` | no | Seasons on. |
| `config/video/seasons/strength` | 100 | Season looks at this per cent of full. |
Options rows "Seasons" (0x1330) and "Season colours" (0x1332), graphics / colour, Serpent Isle only. Manifest: seasons is no at Low and Medium, yes at High and Ultra; the strength row has no preset. Test hook `EXULT_SEASONS=1|0`.
## Off is stock
With the option off nothing is read or allocated and no state is computed: the clock's once-a-minute step tests one static flag, `Environment::weather` tests the same flag, `Lut_look` has no season look. The weather eggs are never touched, on or off. `seasons.mui` checks `expect-season-updates zero`, the weather state and the look are none, and `seasons-pixels.mui` checks 0 graded pixels.
## Checks
- `seasons_test` (`make check`): parsing and bad files, the calendar and tuned lengths, the line and north test, temperature at the season middles and its smoothness over a year (worst hourly step under 0.5 C, no jump at the year's turn), the looks including the north.
- `tools/mui/tests/seasons.mui` (run.sh): off computes nothing; Options rows; summer, winter, autumn, spring a year on; the north in summer, winter and spring; strength; the player's look winning; off again.
- `tests/sir/seasons_test.sh`: runs both scripts, and with shaded light and colour on checks the pictures: each season differs from the others and from the original colours, winter is less saturated than summer, autumn redder than spring.
## Render budget (11 Dec, bench lock, headless, not a quiet Mac: load 3-5)
Reference is the parent commit 49c286748 (feature/relit-session-a, stock behaviour with every look off); new is this branch at 0a9c45602. Five scenes (night still, night walk, day street, fight, rain at Fawn), 20 s each, James's light settings, animation fps 20, scale 1, default threads and 1 thread. Configs: `off` (defaults), `nodata` (option on, a bad `<PATCH>/seasons.txt`, so the file is ignored), `offF` and `onF` (colour overlay forced with `EXULT_SHADED_COLOUR=force`, seasons off and on; the dummy video driver has no renderer, so without force no look is ever drawn). Medians of the per-cell differences; CPU is user+sys per shown frame. p95 is report-only.
| size / threads | config (vs) | cells | p50 diff | p95 diff | CPU per shown frame |
|---|---|---|---|---|---|
| 960x600 default | off (stock) | 10 | -0.03 ms | -0.5 ms | +1.2% |
| 960x600 default | nodata (stock) | 10 | +0.09 ms | -0.5 ms | -0.9% |
| 960x600 default | onF (offF) | 10 | +0.58 ms | -0.4 ms | +8.0% |
| 1146x480 default | off / nodata (stock) | 5 | +0.41 / +0.39 ms | +0.1 / +2.9 ms | +7.5 / +1.4% |
| 1146x480 default | onF (offF) | 5 | +0.34 ms | +0.7 ms | +8.5% |
| 960x600 1 thread | off / nodata (stock) | 5 | +2.65 / -0.53 ms | +21 / -14 ms | noise (-25..+37%) |
| 960x600 1 thread | onF (offF) | 5 | +2.50 ms | +8.9 ms | noise |
| 1146x480 1 thread | onF (offF) | 5 | +1.64 ms | +6.7 ms | +12.6% |
A second, interleaved run (3 rounds, 3 scenes, 960x600, 24 pairs per thread setting; 8 of 72 runs were lost to the scene watchdog and left out): default threads off vs stock p50 +0.03 ms, CPU per frame -5.1%; onF vs offF p50 +0.30 ms, CPU per frame +17.9% (range -47 to +65%); 1 thread off vs stock p50 -0.34 ms; onF vs offF +1.95 ms (+0.55 to +7.5), CPU +8.9%.
Absolute p50 with seasons on at 960x600 default threads: 7.3 ms (limit 8). At 1146x480 it is 8.9 ms, but stock is 9.2 ms there, so the shaded light alone is over at this size. Seasons off and no-data are stock: p50 differences are inside the noise and have no sign (the same stock build moved 6.3 to 7.3 ms between rounds). The machine was loaded and CPU per frame is noisy: the CPU cost with a look on is +8% to +9% at default threads (single-cell range -47 to +65%), above the 5% target; it is the colour look's per-pixel grade, not seasons' own work, which is once per game minute. A cheaper grade is the item to cut next. Raw rows: `/tmp/seasons-run/bench/` (matrix-all.txt, retry-out.txt, summary.md).
## Sanitisers (11 Dec)
Builds of this branch at 0a9c45602 in separate worktrees: `tools/sir/configure-worktree.sh --asan` (clang -O1 `-fsanitize=address,undefined`) and, for TSan, the same script with `CFLAGS/CXXFLAGS=-g -O1 -fsanitize=thread` and `LDFLAGS=-fsanitize=thread`. Headless (`SDL_VIDEO_DRIVER=dummy`): the five bench scenes with seasons on and colour forced (spring), night still and walk in winter (`start_day 100`), and `tests/sir/seasons_test.sh` (seasons.mui 57 pass, seasons-pixels.mui 5 pass, pictures).
- ASan+UBSan: 0 AddressSanitizer reports and 0 `runtime error` lines in every log; all scenes PASS; seasons_test.sh passes in full.
- TSan: 0 ThreadSanitizer warnings in every log. The winter scenes passed in the first run; the five spring scenes hit the 55 s backstop at a 25 s test length and passed in a rerun at 40 s with 0 warnings.
## Known limits
- The season changes at midnight of the 30th day with no blend; the look switches in one step.
- The state follows the Avatar, updated once per game minute, so crossing the climate line changes the look up to a minute later (about a second or two of real time).
- With a look on, the day and overcast palettes stay lit at full ambient (the LUT feature's rule), so the whole picture changes, not only the greens.
- Weather eggs, the sun's day length and the moons' calendar do not read the season yet.
- The grade costs what a colour look costs (`docs/lut_looks.md`); see the budget below. The per-minute update is arithmetic.
## What is next
Weather marks (snow build-up, wet autumn ground) and particles read `Weather_state::climate_season` and `temperature`; the sun's day length and moons can read the day of year.
## Inspiration
The idea comes from the public description of Britannia Relit. No Relit code, data or look files were read or used; the seasons, the looks and the line are ours.
