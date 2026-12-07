# Modern paperdolls and ring slots
How the themed paperdoll and the extra ring slots work, why they work that way, and what they cost.
They are Edition features and off by default. With the option off (or in the Classic menu style), Exult draws and saves exactly as it always has.
The code is in [gumps/Mui_paperdoll.cc](../gumps/Mui_paperdoll.cc) and its header (the window and its plan), `Paperdoll_gump::paint_doll` (split out of the stock paint with no change to the stock path), and `Actor::extra_ring` with `Actor::write_contents` (the ring tags). Data: the `paperdoll_*` sections of `data/bg/gump_info.txt` and `data/si/gump_info.txt`.
Card: `.agents/tasks/pm/cards/paperdolls.md` (local). Integrated in batch 8 (first version), batch 9 (redesign) and batch 11 (static doll size). Shots: `.agents/tasks/paperdolls/shots/index.html` and `.agents/tasks/paperdolls/redesign/built/index.html` (not in the repo).
Related: `live_windows.md` (branch `feature/live-windows`; the paperdoll is non-modal), [modern_ui.md](modern_ui.md) (themes and colour roles).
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
## Design choices
**A hybrid, not a rebuild (James, 2 Dec, option C).** The game's own doll art is kept, drawn by the stock `Paperdoll_gump::paint_doll` at a whole multiple, so every body, head, arm and worn-item variant in `paperdol_info.txt` keeps working and the pixel art stays sharp. Everything around it (title bar, tiles, stats, leader lines) is drawn at display resolution in the theme. A full vector redraw would have meant redrawing every item in every pose.
**It stays a `Paperdoll_gump`.** That keeps the stock picking and dropping, the non-modal gump chain (so live windows work), the drag, and the save path. The window only changes how it paints and where the hot spots are.
**One scale for the whole window.** The plan takes the smaller of 70% of the display height and 66% of its width over a 730 x 474 reference, times Menu size, and shrinks to at most 80% of the display. Every part follows the one scale, so the proportions are the same on every display.
**A static doll.** James's second playtest (2 Dec) found that dolls were bigger than before and some scaled when a weapon came off, because the multiple and the anchor came from the whole picture (head, weapons, shield, cloak). The doll's size and anchor are now fixed for a window size, from a 104 x 108 box that holds the tallest start-kit picture. `paperdoll-static.mui` and `paperdoll-scale.mui` check this for four party members at seven or eight sizes.
**Ring slots as weak tags.** The ring stays in the pack. Nothing moves, `spots` stays 18 entries, and a stock build loads every ring from the save. The cost is that extra slots do nothing in play. The ready effect needs the stock finger spots, so the blocked list keeps those rings out.
**The sidecar is optional.** `paperdoll.dat` exists only with more than two ring slots and a ring worn in an extra tile. At the stock value no file exists, and stock saves are byte-identical (`paperdoll_ring_test.sh`, 156 files).
**Art through the existing route.** Pictograms and the plate come from `gumps.vga` shapes 257 and 258 in the patch folder (Exult Studio edits them), named in `gump_info.txt`. No new file format (rule 13).
**Menu opacity splits the window.** Frame, plate, tiles and stats ground fade with the setting. The doll, items, text and bars stay solid, so the character is always readable.
**Place per display size, not per character.** One saved place per display size, like the conversation window. (Assumed, James to confirm.)
## Timings against the UI budget
Rule 9's UI budget, measured at integration with the UI frame counter under the bench lock (windows open, held, then focus moved). The batch 10 cells are 8 for the doll at 960x600, 1146x480, 1280x800 and 1720x720, Enhanced and Modern. Batch 11 repeated them after the static doll change. Load was 5 to 9 from other work, so the machine was not quiet. `verify_paints` was 0 in every run.
| Budget | Limit | Doll, batch 10 | Doll, batch 11 |
|---|---|---|---|
| Whole frame p50/p95, 960x600 | 16 / 25 ms | 12.2-12.5 / 13.6-18.3 ms | 12.5-13.5 / 14.3-18.0 ms |
| Whole frame p50/p95, 1146x480 | 14 / 25 ms | 8.6-10.5 / 8.7-12.5 ms | 12.0-12.3 / 13.1-21.1 ms |
| Whole frame p50/p95, 1280x800 | 20 / 40 ms | 14.1-14.3 / 17.0-17.2 ms | 16.3-17.5 / 16.6-18.2 ms |
| UI paint p50 / p95 | 1 / 2 ms | 0.34-0.77 / 0.34-1.00 ms | 0.4-0.9 / 0.4-1.0 ms |
| First paint | 40 ms | 19.8-35.8 ms | 21.6-35.1 ms |
| Repaints while held | 0 | 0 | 0 |
1720x720 has no UI budget row. It measured 16.0 / 16.9-17.9 ms in batch 10 and 18.9-19.1 / 19.7-20.1 ms in batch 11, for reference.
`inv-pd expect-first-paint` is a narrower check (open and one full paint of the window alone, median of five): 1.5 to 2.4 ms. The bench's first paint is the whole first frame, which includes the world under the window, so the two figures do not compare.
The window repaints with the gump, on events. Nothing polls. The ring-slot code adds nothing per frame; `Actor::extra_ring` runs when a window paints or a drop lands.
Stock proof: `paperdoll_classic_test.sh` against the base build, 40 of 40 dumps identical (and 92 of 92 in the batch 8 combined run). `paperdoll_ring_test.sh`: 156 stock files identical, `paperdoll.dat` only with rings in extra slots. ASan and UBSan on `paperdoll`, `paperdoll-rings`, `paperdoll-layout`, `paperdoll-redesign`, `paperdoll-scale` and `paperdoll-static`: zero reports. `leaks --atExit`: no new root. `clang-tidy` (batches 8 and 11): style warnings only in `Mui_paperdoll.cc` and the tests; none from bugprone or the analyzer.
Combined checks: `batch8-combined.mui` (the themed paperdoll with Pause off: the clock runs and an NPC walks), `batch9-combined.mui` (opens from the floating shortcut bar's inventory button, skin at 80% opacity, focus walk reaches every tile) and `batch11-combined.mui` (a live Journal open, the doll the same size with and without weapon and shield, Classic stock).
## Known problems and limits
- No hover tooltip: gumps have no mouse-move hook. The plate names the tile that was pressed or focused.
- At 320x200 the stats panel shows health, mana and the first rows that fit (armour, weight), and the focused tile's name is not shown (it would cover the doll).
- The doll is the low-resolution game art at a whole multiple (x1 to x4). The plate softens the contrast with the vector UI, but it shows.
- Switching Paperdoll to Themed does not change a paperdoll that is already open. Reopen it.
- Rings in extra slots give no ready effect. The blocked list keeps out the ones that have one.
- The doll's focus walk (Tab) is not in the UI budget measurement: the frame script uses Tab, which the paperdoll does not take, so its "act" phase has no number. It needs a script that uses the paperdoll's own focus keys.
- The first paint is 35.8 ms in the worst cell (1280x800 Enhanced, batch 10), inside the 40 ms limit with little to spare.
- The stock Classic paperdoll keeps its stock opening place. It can open partly off screen after a display change, as today.
- Open points assumed (James to confirm): the pictogram shape and frames (257, 258) and the 48 x 48 size; the stats panel order; 80% of the display as the largest size; the place saved per display size, not per character; the stock buttons as icon tiles at the foot of the stats panel.
## What's next
These are possibilities. None is scheduled.
- James's own pictograms and plate (the shapes above).
- Hover names, if a gump mouse-move hook is added.
- A party strip on ultrawide displays.
- The character sheet (a separate project) and presets.
- A frame script that exercises the paperdoll's own focus keys.
## Credits
- **The Exult team.** The paperdoll gump, `paperdol_info.txt`, the drag and drop, and the `gump_info.txt` reader are Exult's. The feature reuses them.
- **Layout.** This document follows the layout of the shaded light document (`docs/shaded_light.md` on `feature/shaded-light-clean`).
