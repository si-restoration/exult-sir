# Void fill
Ocean, rocky mountain and ice mountain fill over the unfinished black of Serpent Isle's map. Origin left large areas of the
overworld as plain black where the mountain tops stop; from the ground at a wide view they show as black holes in
the snow. Where a mod's mask marks those tiles, the renderer paints the pixels that are still black after the world
is drawn. Edition feature (`feature/void-fill`), off by default, purely visual: no map, shape, passability or save
data changes.
## The three fill types
Black that Origin left unfinished is one of three things, told apart by the game's own illustrated map (the cloth map,
`SPRITES.VGA` shape 22 frame 0, the picture the world map uses):
| Type | Cloth map colour | Mask value | Painted with |
|---|---|---|---|
| Ocean | blue | 3 + kind | the sea flats Origin used round open water of the same kind (plain, waves, shore), by Origin's own frequency, tile for tile; their sparkle pixels are in the palette's cycling range, so the painted sea animates as the real sea does |
| Snow-capped rocky mountains | grey and white mountain, green and brown land | 2 | Origin's rocky mountain blocks (shapes 180, 182, 183, 324, 969, 983) laid in ridge rows |
| Ice mountains | pale lilac (the frozen north) | 1 | Origin's frozen-north blocks (shapes 437, 444, 448, 466, 477) laid in ridge rows |

### How Origin builds a range, and how the fill copies it (round 4, 5 Dec)
Rule 13: the fill copies the finished ranges of the map instead of mixing tiles. The finished mountains are 64 x 64 mountain tops
(the `mountain_tops` section of `data/si/shape_info.txt`) at lift 5 on the 8-tile lattice, and Origin always lays them as
**blocks** of 2 x 2 tops (16 x 16 tiles, on the chunk grid), for example 183 frames [8 10; 9 11] or 448 frames [0 1; 2 3]. The
blocks go in **rows**: one block type repeated along a row (a ridge row), another type in the next row. In the south range the rows
run 969:8, 183:4, 180:0 or 183:8, then 969:8 again, with a 324:0 block now and then as a divider. A mining script
(`.agents/tasks/black-terrain/fill-4/mine.py`) reads every whole block of the map and writes the blocks, which blocks each kind of row
holds, and which row follows which, as counted. The engine (`Void_fill_core::Lattice`) lays a 16 x 16 block picture (2048 pixels, 256
tiles before it repeats) by those counts: row types from the row-below links, each block of a row by the row's counts. The picture is
Origin's own art, so it gets no brightness steps. Blocks that use the solid black cap 969:12 (Origin's own unfinished top) and
blocks used fewer than 3 times are left out.
Origin's frozen north is mostly flat snow plateau (436:0) ringed by ridges, not rows. For ice mountains in ridge rows, the data
gives the plateau weight 0 and leaves out the snow row-below links, so each ice row is a different ridge row.
Snow or rock for a mountain tile comes from Origin's own tops round it (a vote over 6 cells of 8 tiles each way; the black cap does
not vote) and from the cloth map where no top is near.
Deliberate black (cave surrounds, the margin blocks of `worldmap_si.txt`, the central cave island, the ice halls) is not in the
mask and stays black. The classification is built once by `tools/void_fill_mask.py` and shipped in `void_fill.msk`; nothing is
classified at run time. The script's debug images (`--debug-dir`) show the result on the survey map and projected on the cloth
map. Candidates are the survey's `free4` tiles plus the black tiles of two sea boxes (the north-west sea rectangle and the Fawn bay
island); each is classified by a majority vote over the 5 x 5 picture pixels round its position (the calibration is good to 3 to 5 px),
using the calibration `point` lines of `worldmap_si.txt` (affine fit by least squares). With `--all-ocean` (round 4) every black
tile that is sea on the cloth map is a candidate too (a vote over the 3 x 3 picture pixels round it, 5 of 9 blue), kept 2 tiles from
anything that is neither black nor sea: 164,200 of the 170,407 black tiles that are sea on the cloth map become ocean (96%); the rest
sit next to land or objects. The black on the margin side of the sea coast
that lies in a `block` (tiles x < 496 along the west coast, x >= 2560 on the east) stays black.
### Why ocean is painted and not a map edit
Assumed, James to confirm. A map edit would swap the black flat (shape 48, solid) for a water flat. Water flats are all water-flagged,
and the engine tests the water flag before the solid flag (`Check_terrain` in `objs/chunks.cc`), so ships could then sail into
about 120,000 tiles that are solid today (the Fawn bay island, the north-west rectangle and the coast strips). No solid, not-water
sea flat exists (checked over every flat in `tfa.dat`). A terrain edit also has no toggle and would apply to every save at once. The
painted sea keeps the black solid (nothing can sail or walk into it, as now), is off with the Options toggle, and changes nothing in
saves or data. The cost is that a ship meets an invisible wall where the black used to be; the same holds for the mountain fills.
### Ridges of the large mountain shapes (trial, 4 Dec, superseded)
Looked at as an alternative for the two mountain types. The large mountain shapes (168, 236, 195, 196, 395, 396; 4 x 4 footprint,
5 high, solid) are not whole mountains: each frame is a tile-sized wedge, spike or face, and Origin's ranges are groups of those
pieces placed object by object (the survey counted them as chunk-template objects, but a template slot holds one frame per tile, at most 13 of
256 per template). A trial laying 6 x 6 pieces of each shape in rows (`.agents/tasks/black-terrain/fill-3/shots-ridges`) gives
scattered wedges, not ridgelines. A ridge needs the piece layout copied from a real range with its edge pieces: a design job for
the north range (copy real groups, row by row, with `ifix` `add` ops, solid and lit like the rest). The renderer texture stays
the recommendation until that exists; it can be swapped for ice mountains alone later (mask value 1) without changing the file format.
## What it does
- **Paints only black pixels, only where the mask says.** After `Game_render::paint_map` has drawn the world and
  before the dungeon blackness, each pixel inside the mask that is still black (all of red, green and blue at most
  12 of 63 in palette 0) gets the texture. Everything drawn by the game stays as it is.
- **Textures from the player's own art.** At start the snow and rock pictures are laid from Origin's own mountain blocks in
  ridge rows (`block`, `row` and `rowbelow` lines; see above), 2048 x 2048 pixels, seamless when wrapped. Without those lines the
  round 3 path is used: textures quilted (image quilting with minimum-error cuts) from the 64 x 64 mountain-top frames that
  `void_fill.txt` names, with a world-position brightness variation (value noise, about 40 tiles across). No art is shipped.
- **Snow by snow, rock by rock.** Each mask tile is ice (snow texture), rocky (rock texture) or ocean. The rock share is smoothed over 7 tiles and set
  against a blob noise field, so ice turns into rock in patches over several tiles, and rocky ground carries a few snow patches (`rock_bias`).
  Ocean tiles are painted whole, with no fade, noise or rim reach.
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
Both live in the mod's patch folder, `mod/serpent_restored/data/`. **A feature's data files are not inside any `.flx` and not
copied by `install-build.sh`: they reach the installed game only because the preview's `share/exult/silverseed/mods/serpent_restored`
is a symlink to the mod folder, so they must be in the mod (committed, with a `.gitignore` exception, as `sound_map.txt` is).**
On 4 Dec batch 13 was installed without them (the card said "mod data still to place"), so the option did nothing; `install-build.sh`
now refuses an engine that needs a data file the mod does not have (`tools/sir/required-mod-data.txt`).
`<PATCH>/void_fill.txt` (text, `#` comments):
| Line | Meaning |
|---|---|
| `map N` | The map the mask is for (0 is the overworld). |
| `snow S:F ...`, `rock S:F ...` | Frames the two textures are quilted from. Frames smaller than the patch or with transparent pixels are skipped. |
| `water S:F*W ...`, `water K S:F*W ...` | Optional. 8 x 8 flat frames for ocean tiles; one is picked per tile by a hash of its position, in proportion to its weight W (1 when no `*W`). Without K, or K = 0, the list is for mask value 3; `water K` is the sea of kind K (mask value 3 + K) and falls back to the first list when it has no usable frame. Without any line, ocean tiles stay black. |
| `block K TL,TR,BL,BR*N` | Optional (round 4). K is `snow` or `rock`. A block of four 64 x 64 frames (top left, top right, bottom left, bottom right); blocks are numbered in line order; N (Origin's count) is for the reader. |
| `row K D*N X*n ...` | N rows of Origin's map are mostly block D; such a row holds block X n times. Weight 0 leaves the row out. |
| `rowbelow K A>B*N` | A row of mostly B lies below a row of mostly A, N times. |
| (with `block` and `row` lines for both kinds) | the pictures are laid in ridge rows; `size` is then a multiple of 128 and the `snow`, `rock`, `patch`, `overlap`, `tries`, `edge_shade` and `rock_bias` lines are not used. |
| `size`, `patch`, `overlap`, `tries`, `seed` | Quilt size (a multiple of patch - overlap), block size, overlap, candidates per block, seed. |
| `noise_tiles`, `noise_amount` | Size in tiles and strength of the brightness variation. |
| `edge_shade` | Brightness at the outer edge of the mask (1 = none). |
| `rock_bias` | Raises the rock threshold: more is fewer rock patches inside snow. |
`<PATCH>/void_fill.msk` (binary, little endian): `"SIRVFM01"`, u16 map, u16 chunk count, then per chunk u8 cx, u8 cy
and 64 bytes: the 256 tiles of the chunk row by row, 2 bits each (0 none, 1 ice, 2 rocky, 3 ocean), first tile in the low
bits. `"SIRVFM02"` (round 4) is the same with 128 bytes per chunk, 4 bits a tile (3 + K is ocean of sea kind K). Written by
`tools/void_fill_mask.py` from the black-terrain survey and the cloth map (`--tops`, `--seakind`, `--all-ocean`, `--v2`); round 4:
2,102 chunks, 273 KB for map 0. A bad header, a wrong size or a chunk outside the map turns the fill off with one line on stderr.
## How it is built
- `voidfill_core.{h,cc}`: the pure passes. `Lattice` (ridge rows), `Quilt`, `Brightness_map`, `Value_noise`, `Parse_settings`, `Mask`,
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
Round 4 (5 Dec), under the bench lock but **not on a quiet machine** (load 5-32, 12 GB swap): 960x600, 1146x480 and 1720x720, the
four standard scenes plus the east-mountain scenes, fill off / on / on with 1 thread, James's lighting, fps 20. Fill on against
fill off: median p50 ratio 1.00 over 14 rows, 11 rows within 12%; outliers in both directions follow the load. The absolute budget
is not shown met in that state (fill off fails the same 1720x720 day rows), so the render budget is re-measured at integration.
Table: `.agents/tasks/black-terrain/fill-4/report.md`. The per-frame path is the round 3 one (cached chunk layers); round 4
changes only the start-up pictures (two 2048 x 2048 pictures laid from blocks) and the layer contents.
Round 3 (indicative, not under the lock), headless, 1720 x 720, scale 1, east mountains by day, 25 s, shown frames after the first 6 s,
two runs each. Milliseconds p50 / p95.
| Scene | Off | On | Off, 1 thread | On, 1 thread |
|---|---|---|---|---|
| Still, full repaint every 8 ticks | 6.75 / 9.78, 6.78 / 9.54 | 6.60 / 10.38, 6.58 / 9.57 | 6.83 / 9.08, 6.57 / 11.01 | 6.76 / 9.84, 6.70 / 11.04 |
| Walking a tile every 4 ticks | 6.53 / 9.20, 6.44 / 9.84 | 2.65 / 6.12, 2.72 / 5.92 | 6.74 / 10.61, 6.60 / 9.08 | 6.00 / 8.08, 6.75 / 10.17 |
No measurable cost against off. Start-up cost when the option is on: quilting two textures, once.
## Tests
- `make check`: `voidfill_test` (round 4: the 4-bit mask, sea kinds and weights, block/row/rowbelow parsing and its errors, ridge-row layout determinism and rows; settings, mask reader, quilt determinism, wrap and colours, brightness maps, noise,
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
4. The data: delete `void_fill.txt` and `void_fill.msk` from the mod (or revert the mod branch `content/ocean-fill`). There are no map edits, so nothing else needs undoing.
## Known problems and limits
- The Options row still reads "Fill empty mountains" although the toggle now also paints ocean. A rename is James's call.
- Ice: 19,310 mask tiles (round 3: 429), now taken from Origin's own snow tops round each tile.
- The painted sea picks frames tile by tile, so the wave frames do not join into Origin's longer swell lines; at a sight distance it reads as the real sea. Shore foam pieces (which need their land neighbour) are not painted.
- Origin's real ranges have edge and corner blocks where a range ends; the fill's rows end where the mask ends, so a fill row can stop mid-block against real rim art.
- Black inside a map `block` (the west coast strip at x < 496, the east strip) is deliberate and stays black, so the fill ends in a straight line at the block edge.
- The mask covers map 0, and what shows from outdoor ground at 1720 x 720. A wider view (2560 x 1080) can show black
  beyond it.
- Small black holes can remain where the fade meets deliberate black; that is the fade working as designed.
- The look was approved as a first pass (3 Dec); round 4 (5 Dec) reworks it after James's feedback (more water, the real water
  graphic, Origin's ridge rows, an ice sample).
## What's next
- Wider masks for wider displays; a check that the mask never touches cave floors after map edits.
- Cliff frames for the rim side if the playtest asks for it.
- Upstream: a generic "fill the black under a mask" hook could be proposed later, without the SIR data.
