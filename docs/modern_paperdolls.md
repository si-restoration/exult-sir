# Modern paperdolls and ring slots

First version, written with the feature (the studio model asks for the full design doc after the merge and install). Keep it off public branches until James announces the feature. Shots: `.agents/tasks/paperdolls/shots/index.html` (not in the repo).

## What it is
In Enhanced and Modern, with **Options, Display, Paperdoll = Themed**, opening a character opens `Mui_paperdoll` instead of the stock paperdoll. The redesign of 2 Dec (James chose option C, the hybrid, from `.agents/tasks/paperdolls/redesign/design.md`) draws the whole window at display resolution:
- a title bar with the character's name and the X;
- the game's own doll (every body, head and arm variant of `paperdol_info.txt` and every worn item, painted by the stock `Paperdoll_gump::paint_doll`) at a whole multiple of its game pixels, so the pixel art stays sharp (static: one multiple for every character at a window size, from a fixed 104 x 108 box, the tallest start-kit picture with hair, helm and a raised weapon, and the body picture's place; nothing a character wears changes the doll's size or anchor; `tools/mui/tests/paperdoll-scale.mui` checks the Avatar, Dupre, Shamino and Iolo at eight sizes for one size and anchor, `paperdoll-static.mui` that taking off the weapon and shield changes neither), on a plate with a soft glow, a floor shadow and subtle leader lines from the side tiles to the body;
- a tile for every equipment spot, framed like the window itself (rounded corners and the window's border in Modern, a bevel in Enhanced) in the theme's darker frame shade; left column head, ears, neck, cloak, torso, gloves; right column back, quiver, backpack, right hand, left hand, belt; bottom row legs, feet, the two stock ring spots and the extra ring slots (**Ring slots**, 2 to 6), with the cells the ring slot count leaves free hatched. An empty tile shows a pictogram of the slot;
- a stats panel: health and mana bars, then armour, weight, strength, dexterity, intelligence, combat and mode, and nothing else. The stock stats, save, combat and combat stats buttons are not drawn (Z, S, C and L, and the shortcut bar's disk and combat buttons, do the same); in Black Gate only the halo and mode buttons stay as icon tiles at its foot, because nothing else reaches them.
Classic (menu style Classic) and Paperdoll = Classic always open the stock paperdoll; the dumps are pixel-identical to the base build (`tests/sir/paperdoll_classic_test.sh`, 40 of 40).
Enhanced uses the brown and gold of `data/mui_ultima.thm`, Modern the blues of `data/mui_modern.thm`. Both themes gained six colour roles for this window (`plate`, `plate_glow`, `well`, `bracket` (no longer drawn), `rim` (the leader lines), `glyph`); they are additive, so a theme that lacks them takes them from its own `frame_dark`, `panel_alt`, `accent` and `text_dim`.
## Size and proportions
The window's geometry (`Mui_paperdoll::plan`) is one scale applied to fixed reference sizes (52 px tiles, 6 px gaps, a 220 px stats panel, the theme's title bar): the scale is the smaller of 70% of the display height and 66% of its width over the reference window (730 x 474), times the Menu size, and it shrinks until the window takes at most 80% of the display each way. Every part follows the one scale, so the plate is always six tile pitches high and the stats panel seven, whatever the display. Text has a floor (0.45 of the reference) so it stays readable at 320x200; there the stats use the small role, drop their headings and show the rows that fit. Measured sizes (Modern):

| Display | Modern window | Enhanced window | Tile | Plate | Doll |
|---|---|---|---|---|---|
| 320x200 | 250 x 131 (78% x 66%) | 254 x 135 | 14 | 94 | x1 |
| 960x600 | 618 x 409 (64% x 68%) | 636 x 427 | 45 | 295 | x2 |
| 1146x480 | 509 x 337 (44% x 70%) | 525 x 353 | 37 | 242 | x2 |
| 1280x800 | 828 x 548 (65% x 69%) | 854 x 574 | 60 | 395 | x3 |
| 1720x720 | 757 x 500 (44% x 69%) | 781 x 524 | 55 | 360 | x3 |

Enhanced is a little larger for its thicker stone frame. `inv-pd expect-fit` prints the exact numbers in `tools/mui/tests/paperdoll-redesign.mui`. The ultrawide gets the same window as a 16:9 display of the same height (the height decides), centred.
## Opacity, place and drag
- **Menu opacity**: the frame, plate, glow, shadow, tiles, leader lines and stats ground go to the skin's panel layer, which `Gump_skin` fades with `config/gameplay/menu_opacity` as for the other themed windows; the doll, item art, pictograms, text, bars, button icons and the focus ring stay on the solid layer.
- **Drag**: the window is a gump, so a press anywhere that is not a tile, the doll or a button (the title bar too) drags it, as for the party inventory. When the drag ends the place is kept on the display and saved in `config/gameplay/paperdoll/pos_<W>x<H>` (`"x,y"`, display pixels), one key per display size as the conversation window does. With no saved place the window opens in the middle (staggered by party member).
- **Live windows**: it stays non-modal (it is still a `Paperdoll_gump`), so the world runs behind it when "Pause while windows are open" is off.
## Pictograms and plate from gumps.vga (James's own art)
The pictograms and the plate are drawn in code. Each can be replaced by a shape in `gumps.vga` from the patch folder (the existing override route that Exult Studio edits; no new file format), at the shape and frame the `paperdoll_glyph` section of `gump_info.txt` names. A missing shape or frame keeps the code-drawn picture. Shapes 257 and 258 are the paperdolls block of `docs/sir/registry.md` (above every stock BG and SI gump shape; the world map has 256).

| Shape 257 frame | Slot | | Shape 257 frame | Slot |
|---|---|---|---|---|
| 0 | head | | 8 | backpack |
| 1 | ears | | 9 | right hand |
| 2 | neck | | 10 | left hand |
| 3 | cloak | | 11 | belt |
| 4 | torso | | 12 | legs |
| 5 | gloves | | 13 | feet |
| 6 | back (two-handed and shield) | | 14 | an empty ring slot (both stock fingers and the extra slots) |
| 7 | quiver | | | |

Shape 258 frame 0 is the plate. Art: a pictogram 48 x 48 pixels, hot spot in the centre, palette index 255 transparent, game palette (it is drawn at a whole multiple when the tile is big enough, else scaled down to fit). The plate any size, drawn stretched over the plate (about 400 x 400 suits; its glow and shadow are then the art's, none is added). A mod can renumber them with its own `<PATCH>/gump_info.txt` rows.
## Drag and drop
Pick up from a tile or from the doll; a point on the plate is mapped back through the doll's scale to the stock paperdoll's coordinates, so the stock picking (`Paperdoll_gump::find_object`) and dropping (`find_closest`) work on the big picture. A drop on the plate is the stock drop. A drop elsewhere goes to a container under the cursor, else to the nearest free tile that takes the item (`Actor::fits_in_spot`, or `can_wear_extra_ring` for a ring tile), else to the stock `Actor::add` (best spot, then the pack), else it is refused and goes back. Picking a ring out of an extra tile frees the slot.

## Ring slots: the model
An extra slot is a weak tag on a ring that stays in the character's pack. Nothing moves, `spots` stays 18 entries, and `Actor::write_contents` writes the pack as it always did, so the save file is the stock one and a stock build loads every ring. `Actor::extra_ring(i)` only returns a ring still in this character's pack and not on a spot; the tag falls away by itself when the ring leaves.

Refused in extra slots, because stock usecode or the engine reacts to them only on the two finger spots (`paperdoll_ring_blocked`): Serpent Isle 296 (invisibility, regeneration, blink, reagents rings) and 887 frame 1 (Serpent Ring); Black Gate 296 and 297. Only rings (ready type `lfinger` or `rfinger`) are accepted.

## Save sidecar `<GAMEDAT>/paperdoll.dat`
Text. First line `paperdoll 1`, then one line per worn extra ring: `npc slot shape frame nth`. `nth` counts the rings of that shape and frame in the character's pack (a walk through the pack and bags, readied items skipped), so a stock re-save that reorders the pack cannot give out a different ring: a line that finds nothing is dropped and the ring stays a plain pack item.

- Written only when `ring_slots` > 2 and a ring is worn in an extra slot; otherwise the file is removed. At the stock value no file exists.
- Read on load only when `ring_slots` > 2; at 2 the rings stay in the pack and the file is not rewritten.
- `gamedat.cc` carries it in flex and zip saves like `shortcutbar.dat`; a restore removes it first, so an old save never inherits a stale file.
- Stock Exult ignores the file. Tests: `tests/sir/paperdoll_ring_test.sh` loads the saves in the batch 6 build (no feature code): every item is found, and the stock files of a save with tags and one without are byte for byte equal (156 files).

## gump_info.txt sections
Appended to `data/bg/gump_info.txt` and `data/si/gump_info.txt`; `<PATCH>/gump_info.txt` overrides row by row (`tests/sir/paperdoll_layout_test.sh`). Names do not exist in upstream's file (checked against `origin/master`).
```
%%section paperdoll_slot
# :spot/set/x/y   spot = Ready_type_Exult 0-17
# set 0 Paperdoll_gump drop spots, 1 its item positions, 2 blue gump, 3 Actor_gump,
# 4 the first themed tile cell (no longer read), 5 the redesign's cell on an 8 x 7 grid
:3/5/7/4
%%endsection
%%section paperdoll_stats
# :order/field   0 armour, 1 weight, 2 strength, 3 combat mode, 4 dexterity, 5 intelligence, 6 combat
:0/0
%%endsection
%%section paperdoll_ring_blocked
# :shape/frame   frame -1 = every frame
:887/1
%%endsection
%%section paperdoll_glyph
# :spot/shape    spot 100 = the plate, 101 = an empty ring slot
:0/3900
%%endsection
```
Sets 0 to 3 are the classic numbers, kept as data and tested against `Paperdoll_gump.cc` and `Actor_gump.cc`; the classic gumps still use their built-in values. Set 5: column 0 is the left tile column, 7 the right one, row 6 the bottom row, and the plate fills columns 1-6 of rows 0-5; two spots on one cell share the tile (back_2h and back_shield: the tile shows and takes either). Extra ring tiles fill the free cells of the bottom row. Set 4 rows stay in the file so a save or mod written for the first version still parses.
## Config keys and strings
`config/gameplay/paperdoll/style` (`classic`, `themed`; default `classic`), `config/gameplay/paperdoll/ring_slots` (2 to 6; default 2), `config/gameplay/paperdoll/pos_<W>x<H>` (written by a drag). Strings `0xF00`-`0xF38` of `exultmsg.txt` (slot names `0xF10`-`0xF20`, stats panel `0xF32`-`0xF38`), all inside the registry block 0xF00-0xF3F.
## Gamepad
Up, down, left and right walk the focus over every tile and button tile (`pad_action`); the pointer follows it and the plate shows the focused tile's name and item. The other actions are the paperdoll's. `inv-pd expect-focus-walk` checks that every target is reached, at every size.
## Timings
First paint (open and one full paint, median of five, headless) is checked under 40 ms by `inv-pd expect-first-paint`: 2.4 ms at 1280x800 Modern, 1.8 ms at 1720x720 Modern, 1.5 ms at 1720x720 Enhanced (2 Dec). The window repaints with the gump, on events; nothing polls. The full UI budget is tier (c) at integration.
## Known limits
- No hover tooltip: gumps have no mouse-move hook. The plate names the tile that was pressed or focused.
- At 320x200 the stats panel shows health, mana and the first rows that fit (armour, weight), and the focused tile's name is not shown (it would cover the doll).
- The doll is the low-resolution game art at a whole multiple (x1 to x4); the plate softens the contrast with the vector UI, but it shows.
- Switching Paperdoll to Themed does not change a paperdoll that is already open; reopen it.
- Rings in extra slots give no ready effect; the blocked list keeps the ones that have one out.
- Open points assumed (James to confirm): the pictogram shape and frames (257, 258) and the 48 x 48 size; the stats panel order; 80% of the display as the largest size; the place saved per display size, not per character.
## What is next
James's own pictograms and plate (shapes above), hover names, a party strip on ultrawide displays, the character sheet (separate project), presets.
