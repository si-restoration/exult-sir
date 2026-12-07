# Bestiary and lore codex, journey record

Opt-in (Enhanced and Modern). With `config/gameplay/codex/enabled` off, or no `codex.txt` in the patch folder, nothing is read, counted, polled or saved, and the Quest Journal is the original. Classic never opens the themed journal.

## What the player sees
The Quest Journal (key J) gets a switch at the top: Quests, Codex, Journey.
- **Codex**: Monsters, Books and scrolls, Lore. An entry exists only after the event (a creature fought the party or died to it, a book opened, a global flag set). No "???" slots. Entry text grows by tier: `met`, `killed N`, `opened`, or any condition.
- **Journey**: days travelled (game day), foes slain by the party, gold spent, places found (the world map's visited places; "not tracked" while the map is off).

## Data: `<PATCH>/codex.txt`
```
gold: 644                      (file level: shape counted as gold spent)
entry wolf                     (id: a-z 0-9 _)
  kind: monster                (monster | book | lore)
  shape: 0x1B8                 (monster, book)
  frame: 0                     (book, optional; default any)
  quality: 12                  (book, optional; default any)
  title: Wolf                  (monster: optional, the game's item name is used; book, lore: required)
  stats: killed 5              (monster, optional: when the stat line may show; also needs show_stats)
  tier: met => text            (needs shape)
  tier: killed 3 => text
  tier: opened => text
  tier: flag(1200) => text     (any quest expression, plus met(), killed(), opened())
  + continuation line
```
Shorthand: `met`, `killed N`, `opened`, `known`. An entry shows once any tier is true, then shows the text of every true tier in file order. A book opened without an item (`book_mode_ex`) has shape `0x10000 + the calling usecode function`. `killed()`, `met()` and `opened()` work only in this file, never in `quests.txt`.
A stub is in `quests/mui/codex.txt`. The entry text is mod content.

## Save file
`<GAMEDAT>/codex.txt`, written only while the codex is on and a counter is non-zero (`codex 1`, `met`, `kill`, `open`, `gold` lines). Stock Exult ignores it.

## Hooks (each is one flag test while off)
`Actor::set_target` (first contact with the party), `Actor::die` (killed by the party or Avatar), `book_mode` / `book_mode_ex`, `remove_party_items` (gold). Nothing runs per frame.

## Config
`config/gameplay/codex/enabled`, `show_stats`, `show_total`, `journey` (see `data/mui_config_keys.txt`).

## Registry block (to add to `docs/sir/registry.md` on `feature/sir-docs`)
`codex`: branch `feature/codex`, exultmsg `0x12C0-0x12FF` (0x12C0-0x12E5 used), config prefix `config/gameplay/codex/`, save file `codex.txt`, patch file `codex.txt`. The card's first proposal, 0x11D0-0x120F, was taken by world-map, void-fill and cheat-npc-names. It shares the `tooltips` block below. Key actions, intrinsics, flx.in: none.

## Existing mechanism checked (rule 13)
Autonotes (`add_gflag_text`) are flag-keyed free text and need a flag per entry (about 60 are free), so counters live in `codex.txt`. The quest expression parser and the journal tree widget are reused. `Monster_info` supplies the stat line. Item names on click (`Game_window::show_items`) stay as they are.

## Not in this batch
The ending screen's journey summary and a read intrinsic. Re-reading a book from the codex.

## Timings
UI budget (rule 9) is measured at integration with `EXULT_UI_FRAME_TIMING`. The window is built from the journal's widgets and costs nothing while closed; a hook is a flag test and a map increment on an event.
