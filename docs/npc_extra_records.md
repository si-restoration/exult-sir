# Extra NPC records for old saves

When a mod adds NPCs, a save made before that has no records for them. Exult sizes its NPC list from the save's `npc.dat`, so the new NPCs do not exist in that save, and no usecode intrinsic creates a numbered NPC. This feature (`feature/npc-extra-records`) reads the missing records from the mod's own initial game when the save is loaded.

## What it does

On load, after the save's `npc.dat` header is read:

1. If the game's patch folder has an `initgame.dat` (the mod's initial game, the file a new game starts from), its `npc.dat` is read from the zip.
2. If it lists more NPCs than the save's `npc.dat`, the records for the NPCs the save lacks (numbers `save count` up to `mod count - 1`) are read from it: appearance, name, face, stats, inventory, position, flags, as in a new game.
3. Their schedules are read from the same file's `schedule.dat`.
4. They are written to `npc.dat` and `schedule.dat` with the rest on the next save, so the save has them from then on and this happens once per save.

The mod's usecode then places and starts them as it would in a new game (for example by checking a flag on load).

## When nothing changes

- The patch folder has no `initgame.dat`: nothing is read.
- The save already has as many NPCs as the mod's initial game, or more: nothing is added.
- A new game: its `npc.dat` is the mod's own, so no records are missing.
- Exult Studio and any editing session (`Game::is_editing`): never.

There is no option and no config key. The data file is the switch.

## How it was built (rule 13)

Existing mechanism: `<PATCH>/initgame.dat` is already how a mod supplies its initial NPCs, so it is the data source. A new file or format would only have repeated it. What Exult lacked is using it for NPCs beyond a save's count.

`npc.dat` records have no length field (inventory and scheduled usecode follow the fixed part), so to find where record N starts, the records before it are measured. `npcextra_core.cc` does that with no game state: it knows the fixed part (117 bytes, plus a usecode function name when flag bit 3 is set), the inventory entry list (nested containers, index ids, special entries), and the scheduled usecode run. A virtue stone or an egg keeps other data where a container keeps its type, so the glue passes a filter for those shape classes. The measuring was checked to land exactly on the end of the file for the Serpent Isle Restored initial game and for saves. `npcextra.cc` reads the two zip members and `readnpcs.cc` reads the extra records with the same `Actor::read` as every other NPC.

Schedules are read only when the mod's `schedule.dat` has no script-name table (the table is numbered per file and cannot be merged with the save's); otherwise the extra NPCs get no schedules and a line is printed.

## Limits

- The records are read in their new-game state. Anything the NPC did in the world after the mod was installed is not in the save, since the NPC did not exist.
- Only NPCs the save lacks at the end of the list are added. Records inside the save's range are never replaced.
- Items an extra NPC carries are created with the record. They are not in the world until the NPC is.
- A malformed `initgame.dat` (records that cannot be measured) adds nothing and prints one line.

## Tests

- `make check`: `npcextra_test` (record measuring: plain, usecode-named, inventory with nested containers, index ids, special entries, scheduled usecode, filtered shapes, truncation).
- Headless, with copies of the `si-dec5-day25` fixture and a real slot-3 save, without the upgrader: NPCs 356 to 361 are added, 360 (Michelle) and 361 (Fuku Dragon) have their names, faces 318 and 274, and their 1 and 8 schedule entries (byte-identical to the mod's); a save and reload keeps them and adds nothing a second time; the state dump after reload is identical.
- A new game and a save with no `initgame.dat` in the patch folder give the same state dump as the base build.
