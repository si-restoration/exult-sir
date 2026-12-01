# Modern paperdolls and ring slots

First version, written with the feature (the studio model asks for the full design doc after the merge and install). Keep it off public branches until James announces the feature. Shots: `.agents/tasks/paperdolls/shots/index.html` (not in the repo).

## What it is
In Enhanced and Modern, with **Options, Display, Paperdoll = Themed**, opening a character opens `Mui_paperdoll` instead of the stock paperdoll. It is the stock `Paperdoll_gump` (the doll, the Stats, disk and combat buttons, drag and drop, the two-handed and two-fingered rules, the sounds, the "no room" refusal, the title bar and X) plus an equipment panel painted with the menu theme:

- a tile for every equipment spot, right of the doll, with the item's picture;
- one extra tile for each ring slot above two (**Ring slots**, 2 to 6);
- a strip under the window with the stats (armour, weight, strength, combat mode) and the name of the tile that was pressed or that the gamepad focus is on.

Classic (menu style Classic) and Paperdoll = Classic always open the stock paperdoll; the dumps are pixel-identical to the base build (`tests/sir/paperdoll_classic_test.sh`).

## Why `Mui_paperdoll` is a `Paperdoll_gump`
The card named `Mui_window`. A `Mui_window` is a modal screen with its own loop; the paperdoll must stay non-modal like today's, so the world keeps running when "Pause while windows are open" is off, and it must keep the engine's drag and drop. The inventory screen is built the same way (a `Gump` drawn through `Gump_skin`).

## Drag and drop
Pick up from a tile or from the doll. A drop on the panel goes to a container under the cursor, else to the nearest free tile that takes the item (`Actor::fits_in_spot`, or `can_wear_extra_ring` for a ring tile), else to the stock `Actor::add` (best spot, then the pack), else it is refused and goes back. Picking a ring out of an extra tile frees the slot.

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
# set 0 Paperdoll_gump drop spots, 1 its item positions, 2 blue gump, 3 Actor_gump, 4 themed tile cell (column, row)
:3/4/0/2
%%endsection
%%section paperdoll_stats
# :order/field   0 armour, 1 weight, 2 strength, 3 combat mode
:0/0
%%endsection
%%section paperdoll_ring_blocked
# :shape/frame   frame -1 = every frame
:887/1
%%endsection
```
Sets 0 to 3 are the classic numbers, kept as data and tested against `Paperdoll_gump.cc` and `Actor_gump.cc`; the classic gumps still use their built-in values. A spot without a set 4 row has no tile. The grid is 4 columns wide; extra ring tiles fill the free cells after the last stock tile.

## Config keys and strings
`config/gameplay/paperdoll/style` (`classic`, `themed`; default `classic`), `config/gameplay/paperdoll/ring_slots` (2 to 6; default 2). Strings `0xF00`-`0xF31` of `exultmsg.txt` (slot names `0xF10`-`0xF20`).

## Gamepad
Up, down, left and right walk the focus over every tile and button (`pad_action`); the pointer follows it. The other actions are the paperdoll's. `inv-pd expect-focus-walk` checks that every target is reached.

## Timings
Not measured. Tier (c) at integration (the UI budget). The panel repaints with the gump; nothing polls.

## Known limits
- No hover tooltip: gumps have no mouse-move hook. The strip names the tile that was pressed or focused.
- The window is wider than the stock paperdoll by the panel (about 75 game pixels) and 24 pixels taller; it is moved left when it would leave the screen, and 960x600 and 1146x480 are not yet checked by eye.
- Switching Paperdoll to Themed does not change a paperdoll that is already open; reopen it.
- Rings in extra slots give no ready effect; the blocked list keeps the ones that have one out.
- Female Avatar, Beren and other body types use the stock doll art; only the panel is new.

## What is next
Hover names, a portrait beside the doll (question 4: no for now), the character sheet (separate project), presets.
