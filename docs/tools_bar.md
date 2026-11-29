# Tools bar and quick slots

The Tools bar is one strip at the bottom edge of the game area, drawn over the game (the game area does not
shrink). It shows in the Enhanced and Modern styles when `config/video/toolbar/enabled` is `yes`, and there it
takes the place of the stock shortcut bar. In Classic, or with the option off (the default), the stock
`ShortcutBar_gump` is created and drawn exactly as before.

## Parts, left to right

- **GAME**: menu or save, map, notebook. **PARTY**: inventory, spellbook, combat. Both read the stock shortcut
  bar's table (`gump_info.txt` sections `shortcutbar_icon` and `shortcutbar_action`), so a mod that edited the
  stock bar keeps its actions. Which slots go in which part is a row of `toolbar_items.txt`. The map button
  opens the game's map, as the stock bar does. The PARTY inventory button uses that game's keyring art
  (`party-icon keyring`), in Black Gate and Serpent Isle alike.
- **TOOLS**: one cell per `tool` row of `toolbar_items.txt` (sextant, watch, abacus, whistle, keyring). A cell
  is greyed out until a party member carries the item, shows a count above 1, and its tooltip names who carries
  it. A click uses the item as the inventory's Use (a double-click) does. Readouts (position, time, gold) are
  drawn beside the sextant, watch and abacus while carried, when the strip is wide enough; at a 320-pixel game
  area they are dropped to keep every cell.
- **QUICK**: a character button (click: the next party member), then eight slots for that character. The bar
  follows the camera's character unless the button chose another. A slot holds an item (shape and frame) or a
  spell. It shows the art, the number left (items, or casts the carried reagents allow), and is greyed out when
  it cannot be used ("none left", "no spellbook"). Keys 1-8 or a click use it; a right click clears it.

## Filling a slot

- Drag a carried item onto a slot: the slot remembers its shape and frame, and the item goes back where it was.
- Ctrl-click a spell in an open spellbook: it goes in the selected character's first free slot.
- Not yet: the party inventory's "Assign to slot" action (see Known limits).

## Using a slot

- Item: the character's first carried object of that shape and frame is activated with the same call a
  double-click makes. A target prompt (`click_on_item`, e.g. a potion asking who drinks it) is answered with the
  slot's character through `Usecode_machine::intercept_click_on_item`; the previous intercept is restored. No
  usecode was changed. Time in combat is whatever the item's own use costs.
- Spell: only while the character carries a spellbook that has the spell; `Spellbook_object::can_do_spell` then
  `do_spell(actor, spell, true, in_combat)`, the spellbook's own path (mana, reagents, the spell's usecode).

## Keys

`QUICK_SLOT` (key action 0xEE0, parameter: slot 0-7) can be bound in a keys file. The stock defaults bind 1-8 to
`inventory N`; while the Tools bar is on screen those built-in bindings yield to quick slot N+1. A binding from
the player's keys file or a mod's `patchkeys.txt` always wins. The key editor shows the clash on the
"inventory N" rows ("Tools bar: built-in key uses quick slot N") while the bar is enabled.

## Data: `toolbar_items.txt`

Bundled in `exult_bg.flx` and `exult_si.flx` (after `item_categories.txt`); `<PATCH>/toolbar_items.txt` with any
rows replaces it. One row per line, `#` comments, numbers in decimal or 0x hex:

```
tool <id> <shape> [frame|*]   a TOOLS cell
readout <id> position|time|gold
tool-extra <shape> [frame]    an extra cell without a readout
currency <shape>              shapes the gold readout adds up
game <slot> ...               gump_info.txt shortcut bar slots in GAME
party <slot> ...              shortcut bar slots in PARTY
party-icon <tool id>          the PARTY inventory button wears that tool's art
```

No shape, NPC or sound number is in the C++. The Serpent Isle whistle is shape 649 frame 4 (the Hound's
whistle, as the mod's `hound.uc` uses); the purse joins the gold readout with one `currency` row once it exists.

## Config keys

| Key | Default | Meaning |
|---|---|---|
| `config/video/toolbar/enabled` | `no` | Show the Tools bar (Enhanced and Modern only). |
| `config/video/toolbar/opacity` | `100` | 60-100, the strip layer's alpha. |

Both are in `data/mui_config_keys.txt` and the Options window (Menus group).

## Save file: `<GAMEDAT>/toolbar.dat`

Text, `version 1`, then `slot <npc> <index> item <shape> <frame>` or `slot <npc> <index> spell <number>`. Written
with the game only when the bar is enabled and a slot is assigned (otherwise removed), saved into the savegame
and restored with it. A missing file means no slots; an unknown version or garbage reads as no slots. Stock
Exult ignores the file.

## Drawing and performance

The strip draws only on change. `has_changed` is set by events: a pack add or remove (`contain.cc`), a party
change, a camera change, a slot assigned or used, the game clock's minute (only while a watch is carried), a
setting or style change. `update_gump` rebuilds once and marks the strip dirty; `Gump_manager` skips the layer
render while `needs_render()` is false, so a held screen repaints nothing (`toolsbar.mui` checks it with
`paints expect-same`). The UI budget cells are measured at integration (tier c) with
`tools/mui/tests/frame/toolsbar.mui`.

## Controller contract (for `feature/controller-windows`)

- `Mui_tools_bar* Mui_tools_bar::get()`; `const std::vector<Tools_slot>& slots() const`; `bool use_slot(int)`.
- `bool use_quick(int slot)`; `std::vector<Slot_view> quick_view()` (per slot `{ref, count, usable, reason}`);
  `int selected_npc() const`; `void next_member()`; `focus_move(int)`, `activate_focus()`.
- `Quick_slots::view(int npc, Quick_world&)`, `Quick_slots::use(int npc, int slot, Quick_world&)`,
  `quick_slot_count` = 8.

## Tests

- `make check`: `tools_model_test`, `quick_slots_test`.
- `tools/mui/tests/toolsbar.mui`: Classic unchanged, both themed styles, carried tools, counts, per-character
  slots, items and spells, a sleep potion drunk by the slot's character, keys 1-8 and a player binding winning,
  no repaint while held, save and load, opacity.
- `tools/mui/tests/toolsbar-off.mui`: the stock bar with the option missing, off, and in Classic; no save file.
  It writes the stock bar's layer with `dump-gump`; run it with `EXULT_BIN` set to the base build to compare the
  PGM files byte for byte.
- `toolsbar dump` prints one line per cell and per quick slot, for reading the strip without a screenshot.

## Known limits and next steps

- The inventory screen's "Assign to slot" action is not in this branch (it adds a button to the shared action
  strip of every style).
- The character button shows the name's first letters, not a face.
- Readouts drop on a 320-pixel game area.
- Cheats off: the GAME and PARTY cells whose stock action needs cheats are greyed out.
