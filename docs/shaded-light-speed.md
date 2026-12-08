# Shaded light: the speed pass

Branch `feature/shaded-light-speed`, cut from `sir-integration` `babed73e8`. No new config key, data file or shared-file row: the pass makes the existing light pass cheaper and gives the same picture.

## What and why

Batch 15 (`.agents/tasks/integration/batch15/batch-results.md`) measured the render budget on a quiet machine and missed it at 1720x720 in the day scenes (day-street and fight: p50 24-27 ms against 16) and slightly at 960x600 and 1146x480 (p50 8.1-10 ms against 8). The cost is the lit frame itself, so the fix is a speed pass over the light pass and the scene record, with the picture unchanged.

Every change below gives exactly what the code before it gave: the same levels, sky, fog, flash and tint values for every pixel, so the same picture. There is no tolerance to agree.

## What changed

| Change | Where | What it saves |
|---|---|---|
| Cloud cells | `Shaded_build_cloud_cells`, `Shaded_cloud_cover_pixels` (shadedweather.h) | The per-pixel cloud cover tested every cloud for every pixel. A bitmask per axis of 32 px cells names the clouds whose mask can reach the pixel's cell, and only those are tested, in cloud order. Up to 64 clouds; more falls back to the plain loop. |
| Clear-sun shortcut | `Shaded_sun_term`, `Shaded_cpu::build_sun_near` | In the open, when every column the sun blend reads is at least half a penumbra below the point and has no canopy, the sun's visibility is exactly 1 and the four-column blends are skipped. A per-column table of the highest ceiling and canopy opacity over the 3 x 3 columns round it makes the test one lookup. |
| No `exp` without a lamp | `light_rows` | With no lamp light on a pixel, the lamp term is exactly 0 (exp(-0) is 1), so the level is the sky's. |
| One grid column per pixel | `Shaded_column_for`, `Shaded_weather_open`, `Shaded_sun_term` | The sky map column in front of a pixel was worked out twice (open sky, sun). It is worked out once and passed to both. The wrap into the world tests the range first and divides only for the rare point outside it. |
| Light bin stepped along the row | `light_rows` | `x / bin_size` per pixel (an integer division) became a step at each bin edge. |
| Box rows in runs | `Shaded_record_box_row` (shadedlight.h), `record_spans` | The scene record classified each pixel of an opaque run with `Shaded_classify_box`. A row is now written as a few runs of one face and one height, and a loop only on the east face, where the height climbs. Translucent runs keep the per-pixel loop. |
| Roof seams in bands | `Shaded_cpu::find_roof_seams`, `write_roof_seams` | The seam scan read the whole record on the main thread. It is read only, so bands of rows run on the workers; their lists are joined in row order and written afterwards. |

`EXULT_SHADED_FAST=0` turns the cloud cells and the clear-sun shortcut off (the plain loops), for comparing.

## Checks that the picture is the same

- `EXULT_SHADED_VERIFY=1` (debug) now also relights the whole area with the shortcuts off and compares every weather output (levels, sky, fog code, fog amount, fog light, flash, tint) with the shortcut paint: `verify_fast_paints` and `verify_fast_bad_px` in the `SHADED-DETAIL` line. It also compares the bands' roof seams with one whole-area pass (`verify_seam_paints`, `verify_seam_bad`).
- `shaded_speed_test` (`make check`): about 10,000 random box rows against `Shaded_classify_box` per pixel, and 40 random cloud sets (some across the world's seam) with 40,000 points each, cloud cells against the plain loop.
- Results are in the numbers file (`.agents/tasks/overnight-gfx/shaded-numbers.md`): 0 differing pixels in every verified paint of day-street, fight and night-still, headless, also under ASan+UBSan and TSan.

## Measuring

`EXULT_SHADED_LIGHTBENCH=n` repeats the light pass of one recorded paint (the 40th full paint with weather) n times and prints the fastest and median time: the pass apart from the load on the machine. The wall-clock p95 on this Mac is unreliable (`p95-bisect.md`), so the gate is p50 and CPU time per shown frame. The kit is in `.agents/tasks/overnight-gfx/bench/` (`go.sh`, `ab.sh`, `matrix.sh`, `lb.sh`, `table.py`); every script refuses to run unless `SDL_VIDEO_DRIVER` is `dummy` and the binary is a build-tree path.

## Numbers against the budget

Shown-frame p50 in ms at default threads (8 workers), headless, animation fps 20, the lowest of two to four repeats of 20 s, base `babed73e8` to this branch. Limits: 8 ms at 960x600 and 1146x480, 16 ms at 1720x720. CPU time per shown frame is in the numbers file; it is the gate with p50 because wall-clock p95 on the Mac the bench ran on is unreliable.

| size | night-still | night-walk | day-street | fight |
|---|---|---|---|---|
| 960x600 | 8.9 to 8.9 | 10.6 to 7.7 | 6.5 to 7.2 | 6.5 to 5.0 |
| 1146x480 | 8.4 to 9.0 | 10.1 to 9.3 | 8.1 to 6.7 | 6.9 to 6.6 |
| 1720x720 | 12.2 to 12.8 | 13.9 to 12.0 | 28.2 to 19.8 | 25.5 to 14.4 |

The light pass of one day-street paint at 1720x720 on one thread: 64.8 ms with the shortcuts off, 24.3 ms now. CPU per shown frame in day-street at 1720x720: 75 to 40 ms. The p95 (23.5 ms at 1720x720 day-street) is inside its 40 ms limit. Full tables, the sanitiser runs and the commands: `.agents/tasks/overnight-gfx/shaded-numbers.md`.

## Known limits

- 1720x720 day-street is still above its p50 budget. About a third of its shown frames are cheap (7-8 ms) and the rest paint a large part of the screen, where the light pass, the scene record on the main thread and the colour overlay add up.
- Night scenes at 960x600 and 1146x480 sit at the limit (8.4-9 ms against 8) both before and after: the lamp loop and the shadow-map sampling are the cost there, and the pass does not touch them.
- The scene record is written on the main thread while the world paints. Rows of the record could be written in bands on the workers if the painted shapes were queued and replayed per band; the order of the queue keeps the result the same. Not done: the shape cache and the silhouette cache must outlive the queue.
- With weather on, `plan_relight` does not keep levels between paints, so every paint lights its whole clip. Keeping the weather terms between paints needs them to be the same bits for the same world pixel, which the screen-relative positions in `light_rows` do not give. That would change rounding in the last bit and is not exact.

## What is next

1. Count the paints of the day scenes by size and cause (scroll strips, moving shapes, light changes, cloud steps) to see why so many cover most of the screen.
2. Lamp loop: per-light constants once per call, and the shadow tap sampling.
3. Queue the scene record and write it in bands.
4. Per-lift solid masks for `Shaded_weather_open` under roofs (the 4-tap path).
