# Colour looks (LUT)
Branch `feature/relit-session-a` (session A, R2). Card: `.agents/tasks/pm/cards/relit-lut-looks.md`. Registry block: `docs/sir/registry.md` section 26 (ids 0x1310-0x131F).
A colour look is a 3D colour table in the common `.cube` format. It regrades the lit picture: film, sepia, noir, a 16-colour EGA cut and more. The default is none, which is the stock picture. Shaded light has to be on.
## How it works and why
- The look is folded into the light overlay's colour pass, not run as a separate screen pass. `Shaded_cpu::colour_rows` already computes a multiply and an add colour for every relit pixel. After the fog it now also grades the pixel's final colour through the table. This costs one table lookup per relit pixel and no extra full-screen buffer or draw.
- Only relit indices are graded. Other palette indices are drawn from the displayed palette, ungraded. The user interface (gumps, menus, text) is drawn after the overlay, so it is never graded.
- `lut_core.{h,cc}` is pure: parse, sample, grade, on plain arrays with no SDL and no game state (rule 12), so the pass can move to other cores or a GPU. `lut_look.{h,cc}` is the game side: it reads the config once, loads the table when the choice changes and keeps it. With no look chosen nothing is loaded or allocated.
- A direct-mapped cache of 2048 slots per call, keyed by (multiply, add, index), skips repeat work. It replaced a previous-pixel reuse and cut the full-pass cost from about 3 ms to 0.3-0.6 ms.
- With a look on, the daylight and overcast palettes stay "lit" in `lightable_palette` and `filter_palette` (`lut_wanted()`), because a look has to grade the day too. That is the cost of a look in daylight: the day light pass runs, which it does not for stock day.
- `Lut_look::get_key()` is part of the light's `levels_key`. A change sets a full repaint and applies the palette again.
- The 8-bit path (shaded light off) is not graded.
## Format
A subset of Adobe/Resolve `.cube`: `TITLE`, `LUT_3D_SIZE N` (2 to 65), `DOMAIN_MIN`, `DOMAIN_MAX`, then N^3 rows of three numbers, red fastest. 1D tables are refused. A table's `# interpolation: nearest` comment (ours; other tools ignore it) selects nearest-node lookup. Without it the lookup is tetrahedral, which is smooth.
- Tetrahedral interpolation suits smooth looks. Nearest suits the palette-cut looks, `posterize` and `ega`, where blending between nodes would make colours that are not in the set.
- A bad file prints one line, `LUT: NAME.cube ignored, line N: why`, and the game carries on with no look. Example: `LUT: broken.cube ignored, line 4: expected 27 rows, found 2`.
## Shipped looks
`vivid`, `warm_film`, `teal_orange`, `storybook`, `faded_print`, `cross_process`, `bleach_bypass`, `sepia`, `noir`, `posterize`, `ega` (17-point tables of 80-130 KB each, in `data/luts/`, in `exult.flx`). `tools/sir/make-luts.py` writes them; running it again changes nothing. They are original work from plain colour maths (lift, gamma, gain, channel mixing, saturation, tone curves).
## How to add a look
Put `NAME.cube` in `<PATCH>/luts/` (the mod's patch folder; a name is letters, digits, `_` and `-`, so it cannot point outside that folder) and set `config/video/lut/file` to `NAME`. A patch file wins over a bundled one of the same name. The Options row lists the bundled looks; a mod's look is set through the config editor.
## Settings
| Config key | Default | Meaning |
|---|---|---|
| `config/video/lut/file` | none | `none`, a bundled name or a `<PATCH>/luts` name. |
| `config/video/lut/strength` | 100 | 0-100. 0 is the original colours and counts as no look (nothing graded, nothing lit extra). |
Options rows "Colour look" (0x1310, 0x1311; labels 0x1314-0x131F) and "Look strength" (0x1312, 0x1313), graphics / colour. No preset picks a look, since it is taste. Both apply at once. `EXULT_LUT=NAME[,STRENGTH]` overrides the config for tests.
## Checks and timings
- `lut_test`: parse, sampling, grading and bad-file cases (in `make check`).
- `tests/sir/lut_test.sh`: all 11 looks differ from none at 06, 12 and 23 h in 85-97% of pixels; strength 0 matches none (the counter is 0); a gump's solid area (84495 px) is identical with the look on and off while 83.6% of the screen differs; posterize leaves 15 and ega 8 distinct colours in a flat crop. With a base build (`lut_test.sh BASE_EXULT`) each build is shot twice per hour: the best pair across the builds must share as many colours as the worse pair within one build (clouds are random, people walk and torches flicker, so two runs of one build differ too), and the colour tables in the dump (ramp, remap and colour LUT levels, 66 lines) must be identical; strength 0 against none is judged the same way. Against f7ffd5370: none against base, cross best 0.9944 / 0.9932 / 0.9989 at 06 / 12 / 23 h, within 0.9832 / 0.9726 / 0.9887, tables identical; strength 0 against none, cross best 0.9996 / 0.9977 / 0.9995, tables identical.
- Cost at 960x600 with `EXULT_SHADED_TIMING`, on a machine that was not quiet, two runs each, full-pass light average: night still none 3.5 / 4.2 ms, teal_orange 4.1 / 4.5 ms; day street none 5.8 / 6.0 ms, teal_orange 5.9 / 5.9 ms. The average over all light passes at night rose from 0.40 to 0.60 ms, and with a look on there are more light passes (night 375 to 428).
- Frame bench (perf2 runner, `SHOWN-TIMING`, colour forced on, 20 s each, one run per cell, load 3.4-5.2, not quiet), p50 / p95 ms:

| scene | look | 8 threads 960x600 | 1 thread 960x600 | 8 threads 1720x720 |
|---|---|---|---|---|
| night-still | none | 6.2 / 23.4 | 3.9 / 27.6 | 8.6 / 25.0 |
| night-still | teal_orange | 6.4 / 20.9 | 5.4 / 30.3 | 12.4 / 30.1 |
| day-street | none | 6.3 / 17.8 | 15.0 / 34.3 | 21.7 / 26.1 |
| day-street | teal_orange | 7.2 / 18.2 | 13.9 / 40.4 | 22.5 / 34.2 |

  Posterize runs swung from near none to several times slower between repeats as the machine load rose to 7-10. The slow runs were slow everywhere (the map paint, which the look does not touch, was 6 times slower too), and a profile showed no look code among the hot spots. On a quieter run, posterize at night-still with 1 thread was p50 9.2 / p95 40.4 ms, and the full-paint light pass 20.6 ms against 16.5 ms with no look. The budget run on a quiet machine is left to integration.
## Known limits
- A look maps the colours the game shows, and the game only has 256 of them, so a gentle look barely changes the picture. `faded_print` and `warm_film` are subtle by design.
- The grade follows the shaded light on-screen colours, so a look needs shaded light on and is stock without it.
- Windows, menus and text are never graded.
## What is next
A look per region or per time of day, blending between two looks over a fade, and a Studio preview.
## Inspiration
The idea comes from the public description of Britannia Relit; design here is from that description plus Exult's own data and our shaded-light grid. No Relit code, data tables or LUT files were read or used.
