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
## Known limits
- The season changes at midnight of the 30th day with no blend; the look switches in one step.
- The state follows the Avatar, updated once per game minute, so crossing the climate line changes the look up to a minute later (about a second or two of real time).
- With a look on, the day and overcast palettes stay lit at full ambient (the LUT feature's rule), so the whole picture changes, not only the greens.
- Weather eggs, the sun's day length and the moons' calendar do not read the season yet.
- Not measured against the render budget here: the grade is the LUT feature's cost (`docs/lut_looks.md`); the per-minute update is arithmetic.
## What is next
Weather marks (snow build-up, wet autumn ground) and particles read `Weather_state::climate_season` and `temperature`; the sun's day length and moons can read the day of year.
## Inspiration
The idea comes from the public description of Britannia Relit. No Relit code, data or look files were read or used; the seasons, the looks and the line are ours.
