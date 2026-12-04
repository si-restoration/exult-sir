# Void fill
Snow and rock texture over the unfinished black rock of Serpent Isle's mountains. Origin left large areas of the
overworld as plain black where the mountain tops stop; from the ground at a wide view they show as black holes in
the snow. Where a mod's mask marks those tiles, the renderer paints the pixels that are still black after the world
is drawn. Edition feature (`feature/void-fill`), off by default, purely visual: no map, shape, passability or save
data changes.
## What it does
- **Paints only black pixels, only where the mask says.** After `Game_render::paint_map` has drawn the world and
  before the dungeon blackness, each pixel inside the mask that is still black (all of red, green and blue at most
  12 of 63 in palette 0) gets the texture. Everything drawn by the game stays as it is.
- **Textures from the player's own art.** At start the snow and rock textures are quilted (image quilting with
  minimum-error cuts, 1008 x 1008 pixels, seamless when wrapped) from the 64 x 64 mountain-top frames that
  `void_fill.txt` names (shapes 983 and 183 in Serpent Isle). No art is shipped. A world-position brightness
  variation (value noise, about 40 tiles across) hides the repeat.
- **Snow by snow, rock by rock.** Each mask tile is snow or rock. The rock share is smoothed over 7 tiles and set
  against a blob noise field, so snow turns into rock in patches over several tiles.
- **Joins the rim, fades into deliberate black.** Outside the mask's own tiles the fill fades out (caves, the map
  margin and the north-west sea rectangle stay black). In the fade, black next to a drawn pixel (a lifted rim, the
  water's edge) is still filled within a reach of 4 to 24 pixels. Both the fade edge and the reach vary in blobs a
  few pixels across, so edges are ragged and never a dotted or ruled line.
- **Hidden under a roof.** When the party is under a roof (render skip lift below 6) the lift-5 tops are not drawn
  and the black is cave rock: nothing is painted, as with the real mountain tops.
- **Lit like the ground.** With shaded light on, the fill records a ground plane (`Shaded_light::record_plane`, as
  `paint_chunk_flats` does), so torches, the night ambient and the night tint reach it.
- **Weather, distant views.** Rain, snow, fog and clouds are drawn after it and light it as the ground. Views made
  through `paint_map_at_tile` (the crystal ball, for example) and the save-game mini screenshot get the fill too,
  since they go through `paint_map`. The illustrated world map draws its own picture and is not affected.
## Options and config
| Key | Default | Meaning |
|---|---|---|
| `config/video/void_fill` | `no` | The feature. Off, or either data file missing, or a map other than the file's: nothing is read and the picture is stock. |
Options row: Screen > Look, "Fill empty mountains" (exultmsg 0x11F0, help 0x11F1). It takes effect at once: turning
it off drops the textures and the cached layers; turning it on reads the files on the next paint. No restart.
## Data files (read only when the option is on)
Both live in the mod's patch folder.
`<PATCH>/void_fill.txt` (text, `#` comments):
| Line | Meaning |
|---|---|
| `map N` | The map the mask is for (0 is the overworld). |
| `snow S:F ...`, `rock S:F ...` | Frames the two textures are quilted from. Frames smaller than the patch or with transparent pixels are skipped. |
| `size`, `patch`, `overlap`, `tries`, `seed` | Quilt size (a multiple of patch - overlap), block size, overlap, candidates per block, seed. |
| `noise_tiles`, `noise_amount` | Size in tiles and strength of the brightness variation. |
| `edge_shade` | Brightness at the outer edge of the mask (1 = none). |
| `rock_bias` | Raises the rock threshold: more is fewer rock patches inside snow. |
`<PATCH>/void_fill.msk` (binary, little endian): `"SIRVFM01"`, u16 map, u16 chunk count, then per chunk u8 cx, u8 cy
and 64 bytes: the 256 tiles of the chunk row by row, 2 bits each (0 none, 1 snow, 2 rock), first tile in the low
bits. Written by `tools/void_fill_mask.py` from the black-terrain survey; 1,832 chunks, 120 KB for map 0. A bad
header, a wrong size or a chunk outside the map turns the fill off with one line on stderr.
## How it is built
- `voidfill_core.{h,cc}`: the pure passes. `Quilt`, `Brightness_map`, `Value_noise`, `Parse_settings`, `Mask`,
  `Build_chunk_layer`, `Collect_rim` and `Paint_solid` take pictures, tables and numbers and touch no SDL or game
  state, so they can move to worker threads or a GPU pass (engineering policy rule 12). Unit tests in
  `voidfill_test.cc` (`make check`).
- `voidfill.{h,cc}`: the game side. Reads the option and the files, quilts the textures, keeps the layer cache and
  hooks into `paint_map` (one line in `gamerend.cc`).
- **Cached per chunk.** The fill of a 16 x 16 tile chunk (128 x 128 pixels: palette index and mode per pixel, plus
  the list of rim pixels) depends only on the mask, so it is built once, the first time the chunk shows, and kept.
  At most 192 layers are kept; when there are more, those not used in the last paint go. A frame lays the kept
  layers over the black pixels: rim pixels are decided first on the picture as the world drew it, then solid pixels
  are painted, then the rim pixels. There is no per-frame copy, blur or noise, and no work when the option is off,
  under a roof, or when no chunk near the mask is in view.
## Timings
Headless, 1720 x 720, scale 1, east mountains by day, 25 s, shown frames after the first 6 s, two runs each, not
under the bench lock (indicative; the render budget is measured at integration). Milliseconds p50 / p95.
| Scene | Off | On | Off, 1 thread | On, 1 thread |
|---|---|---|---|---|
| Still, full repaint every 8 ticks | 6.75 / 9.78, 6.78 / 9.54 | 6.60 / 10.38, 6.58 / 9.57 | 6.83 / 9.08, 6.57 / 11.01 | 6.76 / 9.84, 6.70 / 11.04 |
| Walking a tile every 4 ticks | 6.53 / 9.20, 6.44 / 9.84 | 2.65 / 6.12, 2.72 / 5.92 | 6.74 / 10.61, 6.60 / 9.08 | 6.00 / 8.08, 6.75 / 10.17 |
No measurable cost against off. Start-up cost when the option is on: quilting two textures, once.
## Tests
- `make check`: `voidfill_test` (settings, mask reader, quilt determinism, wrap and colours, brightness maps, noise,
  layers, two-phase painting, clipping).
- `tools/mui/tests/voidfill-run.sh` (export `SIR_ROOT` first): `voidfill.mui` (Options row, off is black, on fills,
  still repaints build nothing, hidden under a roof, with snow falling, Classic style, off again) and
  `voidfill-nodata.mui` (option on, no data: picture unchanged). The fixture `tools/mui/tests/voidfill/` holds a
  13 KB slice of the mask (`slice_mask.py`) and the data file.
- Stock-unchanged proof: headless shots of four views with the option off and with it on without data are equal
  within the run-to-run difference of the water animation.
## Removing it
The feature is self-contained so it can be rolled back at once:
1. At run time: turn "Fill empty mountains" off (or set `config/video/void_fill` to `no`). Nothing is read or
   painted; the picture is stock. No restart.
2. In a build: leave `feature/void-fill` out of the batch, or `git revert -m 1 <merge>` of its merge. Its own files
   are `voidfill.{h,cc}`, `voidfill_core.{h,cc}`, `voidfill_test.cc`, `tools/void_fill_mask.py`, this doc and
   `tools/mui/tests/voidfill*`. The wiring lines are: the `paint_map` call in `gamerend.cc`; the build lists
   (`Makefile.am`, `Makefile.common`, msvc, iOS); the Options row and its refresh in `Mui_options_model.cc`;
   exultmsg 0x11F0-0x11F1; the key in `mui_config_keys.txt`; the test commands in `Mui_selftest.cc`.
3. Nothing is written to saves, so saves made with it load the same without it.
## Known problems and limits
- The mask covers map 0, and what shows from outdoor ground at 1720 x 720. A wider view (2560 x 1080) can show black
  beyond it.
- Small black holes can remain where the fade meets deliberate black; that is the fade working as designed.
- Snow texture uses flat mountain-top frames; the rim's cliff faces are not quilted in.
- The look was approved as a first pass (3 Dec).
## What's next
- Wider masks for wider displays; a check that the mask never touches cave floors after map edits.
- Cliff frames for the rim side if the playtest asks for it.
- Upstream: a generic "fill the black under a mask" hook could be proposed later, without the SIR data.
