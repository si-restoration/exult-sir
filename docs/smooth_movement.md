# Smooth walking and smooth zoom

Two opt-in play-feel options on one branch (`feature/smooth-movement`). Both are off by default; off is
the stock step, scroll and game area.

## Smooth walking

People and creatures glide from tile to tile instead of jumping a tile (8 game pixels) a step, and the
view glides with the Avatar, so the Avatar stays put on screen while the world moves.

Adapted from XCAST3D's `standalone/smooth-walking` branch (commit `2e43a500f`, Quest of the Companions,
github.com/xcast3d/exult-co-op-mode, GPL-2.0 or later, the same licence as Exult). The change is re-applied
as our commit with a `Co-authored-by` trailer naming him; the code comments that carry his logic say so.

### How it works

- `Actor::movef` notes where the actor is drawn before a step. After the step it starts a glide: the
  offset from the new tile back to the old drawn place, shrinking to nothing over the step's time. The
  time is the time since the last step (or the walking speed), plus a quarter, at least 30 ms. A glide
  still running when the next step comes carries on from where the actor is drawn, so walking has no
  stops between steps. Jumps (more than 2 tiles, or 5 lifts) and map changes do not glide.
- `Game_window::get_shape_location` and `get_shape_rect` add the glide offset, so painting, clicks and
  dirty areas use where the actor is drawn. Pathfinding, collision, schedules, combat and usecode only see
  the tile; a walk gives the same tile sequence on and off.
- `Game_window::update_gliders` runs once per main-loop pass and dirties the old and new area of each
  gliding actor. The list is empty when nothing glides, so a still scene repaints nothing.
- `Game_window::paint_camera_glide` follows the view's whole-tile scrolls and paints the view offset by
  what is left of the camera actor's glide, using the same sub-tile offsets (`scrolltx_lo`) as smooth
  scrolling. It takes the place of smooth scrolling while walking; smooth scrolling still drives ships and
  carts.
- NPCs walk left, right, left without the standing frame between steps (they looked as if they stopped
  every other tile). This uses the existing frame sequences (`avatar_frames`), no shape numbers.
- The party's leader takes 1.41 times as long over a diagonal step, which goes 1.41 times as far
  (diagonals were faster than straight steps), and followers glide in time with the leader.
- Mouse walking aims from the Avatar's tile, not its drawn place, or on diagonals the direction swung
  between two on alternate steps.
- Carried lights (shaded light) are placed with `get_shape_location`, so they move with the drawn actor.

Each of the changes above is behind `is_smooth_walk()`; off, every code path is the stock one.

### What we changed from his branch

- Default **off** (`config/gameplay/smooth_walking` = `no`); his branch defaults to on.
- The label and help are in `exultmsg.txt` (0x1250, 0x1251), and the option is a row in the themed
  Options window (Screen > Look) as well as the Classic Game Display gump. It shows in Classic, Enhanced
  and Modern (it is a play-feel option, not a theme).
- The log variable is `EXULT_GLIDE_LOG=<file>` (was `QOTC_GLIDE_LOG`).
- The diagonal timing and the mouse aim from the tile apply only with the option on.

## Smooth zoom

Where the mod's `<PATCH>/zoom_regions.txt` puts the Avatar in an `in` region (a town), the view eases
closer; in an `out` region (the wilderness) it eases further out. Elsewhere it is the game area of the
video settings.

### Rule 13: what Exult already has

- The game area and scale of the Video options (`config/video/game/width`, `height`, `scale`,
  `fill_mode`) and the map editor's zoom keys (`increase_scaleval`, which calls `Game_window::resized`)
  are Exult's way to change how much of the world shows. The zoom uses the same mechanism: it changes the
  game area through `Image_window::resized`, keeping the scale, scaler and fill mode, and the fill scaler
  stretches it over the window as usual.
- A change of level is eased with a crop of the presented picture (`Image_window::set_view_crop`), drawn by
  the renderer in `UpdateRect`. Upstream PR #1066 (GPU scalers) changes how the picture is scaled, not this
  last draw, so the crop carries over; with #1066 the crop is one source rectangle of its final texture.
- No new options page: the row sits in Screen > Look beside smooth scrolling and smooth walking.
- Why a new data file: no existing file says where on the map the view should be closer. The regions are
  map rectangles, so they sit with the mod's data in its patch folder, like `void_fill.txt`.

### Data format: `zoom_regions.txt`

One entry per line; `#` starts a comment.

| Line | Meaning |
|---|---|
| `ease_ms N` | Time of a change of level, 0 to 5000 ms (default 400). |
| `zoom_in F` | Factor of the `in` level, 1 to 3 (default 1.5: two thirds of the area each way). |
| `zoom_out F` | Factor of the `out` level, 0.5 to 1 (default 0.75: a third more each way). |
| `region MAP X0 Y0 X1 Y1 LEVEL` | Tiles X0..X1, Y0..Y1 of map MAP, ends included; LEVEL is `in`, `normal` or `out`. The first region holding the tile wins; no region is `normal`. |

A bad line turns the zoom off with a message (`smooth zoom: zoom_regions.txt line N: ...`).

### How it works

- `Smooth_zoom::tick` runs once per main-loop pass. Off, or no data, it returns at once. On, it looks
  up the Avatar's tile every 250 ms (no per-frame look-up of the data).
- Combat, a conversation (faces on screen), an open gump and the map editor hold the current level.
- A step in keeps the larger area, eases a crop from the whole picture to the part the smaller area will
  show, then sets the smaller area (centred on the Avatar, as a resize does) and drops the crop. A step out
  sets the larger area at once, starts the crop at the part that was on screen, and eases it open. The
  crop's end matches the new area to the tile, so there is no jump.
- The factor eases by ratio (smoothstep in time, geometric in size), so a step in and a step out look the
  same speed.
- The window stays where it is on a zoom (`Image_window::set_keep_window_place`); a stock resize still
  centres it.
- If the game area changes elsewhere (the Video options), that area is the new normal.
- Only the Fill, Fit and Aspect Correct Fit fill modes zoom; the centred modes keep their pixel size, so
  the zoom leaves them alone.
- The pure parts (parsing, levels, easing, areas) are in `smoothzoom_core.{h,cc}` with no SDL or game
  state, tested by `smoothzoom_test` in `make check`.

### Config keys and ids

| Key | Values | Default |
|---|---|---|
| `config/gameplay/smooth_walking` | `yes`, `no` | `no` |
| `config/video/smooth_zoom` | `yes`, `no` | `no` |

exultmsg ids: 0x1250-0x125F smooth walking (0x1250 label, 0x1251 help), 0x1260-0x126F smooth zoom (0x1260
label, 0x1261 help). No key actions, intrinsics or save files.

## Tests

- `make check`: `smoothzoom_test` (data file, levels, easing, areas).
- `tools/mui/tests/smooth-run.sh` (headless, SDL dummy video): `smooth-walk.mui` walks the Avatar with the
  option off (no glide) and on, with `EXULT_GLIDE_LOG`; `smooth-check.py` then checks the log: glided steps,
  sensible glide times, and the Avatar moving at most 2 pixels a frame on screen while the view glides.
  `smooth-zoom.mui` checks off (stock area everywhere), the Options rows, on (in, out, normal areas),
  combat holding the level, and off again restoring the area.
- Both scripts also run in the default `tools/mui/tests/run.sh` set.

## Timings
Two sets of numbers. Both are report-only for p95: this Mac's p95 is unreliable under load (load 3-7 during the runs).
**Features off (batch 16 A/B, head df9fe5407 against batch 15, 8 Dec).** Both options off, no `zoom_regions.txt`: on the quiet repeat every pair was within about 3% on p50 and on CPU per shown frame (1720x720 night-still 14.8 vs 15.2 ms p50, 56.4 vs 57.4 ms CPU; 960x600 day-street 7.7 vs 7.5 ms and 31.6 vs 31.1 ms). Features off cost nothing. The branch's own check: both options off, base a9e5f2c82 against the branch, two still scenes (Fawn, the start), 0 differing pixels.
**Options on (feature card, 960x600, shaded light on, fps 20; wall-clock ms of shown frames p50 / p95; CPU is per shown frame p50).**
| Scene | Threads | Off | Walk | Walk + zoom in | Walk + zoom out | CPU off / walk / in / out |
|---|---|---|---|---|---|---|
| night-walk | default | 9.7 / 33.1 | 6.6 / 21.7 | 7.5 / 22.4 | 9.1 / 29.0 | 52.0 / 18.4 / 18.9 / 20.7 ms |
| night-walk | 1 | 11.3 / 54.1 | 7.4 / 57.3 | 7.8 / 28.1 | 8.0 / 57.9 | 42.8 / 45.6 / 15.5 / 17.5 ms |
| day-street | default | 8.7 / 23.7 | 6.1 / 19.1 | 6.1 / 16.8 | 6.8 / 26.5 | 29.3 / 6.9 / 6.7 / 11.5 ms |
| day-street | 1 | 23.5 / 45.0 | 6.1 / 37.6 | 6.2 / 26.7 | 25.1 / 58.3 | 39.9 / 5.2 / 5.2 / 53.7 ms |
Reading: smooth walking repaints every frame while a glide runs, so it shows 2 to 2.5 times as many frames for about the same total CPU (night-walk default: 8.0 s against 8.4 s of CPU in 20 s). Zoom in shows a smaller area and is cheaper. Zoom out (0.75) shows a 1.78 times larger area and is the expensive case (day-street at 1 thread, p50 25 ms). Memory: 25 zoom resizes in one run add 3 MB of peak RSS, with no growth per resize.
**Checks at batch 16.** ASan+UBSan: `smooth-walk.mui` 5/0 and `smooth-zoom.mui` 18/0, zero reports. `leaks --atExit`: smooth-walk 4 leaks, 896 B; smooth-zoom 1256 root leaks, 320 KB. Every root is an object of a loaded chunk held at exit (terrain, ireg, ifix, egg, animator), the upstream exit teardown family seen in batches 13 to 15, and the zoom-out loads more chunks; no root names smooth-zoom code. The frame cost of the options on was not re-measured at integration; the table is the branch's own run.
## Known problems and limits

- Glide steps are whole game pixels per frame (1 to 2 px), so a very low frame rate shows some roughness.
- While walking with smooth walking on, the view repaints the whole game area each frame, as smooth
  scrolling does; with shaded light on, a moving view relights each frame (the same as smooth scrolling).
- During the 400 ms of a zoom change the mouse maps to the uncropped picture, so a click in that time lands
  slightly off. After the change the mapping is exact again.
- A zoom change rebuilds the game surfaces once (one slower frame at the edge of a region).
- The zoom has no bundled data: the mod ships `zoom_regions.txt`.
- clang-tidy (rule 11) reported new warnings on the branch's lines at batch 16 (16 in `smoothzoom.cc`); non-blocking so far, to clean up.
- ci-macos never got a hosted runner for df9fe5407; macOS is covered by the local build, `make check` and `run.sh`.
- Zoom out is the costly direction with shaded light at 1 thread (see Timings).

## Design notes
- Why default off and a play-feel option: gliding changes how the game looks and feels at every step, and the zoom changes how much of the map shows, so neither is a bug fix. Walking and zoom are separate keys so they can be used alone.
- Why the glide offset sits in draw positions only: pathfinding, combat, schedules and usecode must see the same tile sequence on and off, so a saved game and a test run play the same.
- Why the zoom reuses the video game-area path: the scaler, fill mode and window code already handle a resize, so the zoom changes the area and eases a crop of the presented picture instead of adding a scaler.

## What's next

- The mod's `zoom_regions.txt` for the towns and the wilderness (mod stream).
- Ship-and-cart gliding stays on smooth scrolling; a glide for barges could follow.
- With #1066, the crop can use its GPU path directly; the zoom could then ease without a surface rebuild.
