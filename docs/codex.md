# Bestiary, Library and journey record
The player-facing names are Bestiary (monsters and animals) and Library (books, scrolls and lore). The feature was called the Codex until 7 Dec, and the word was dropped because the Codex has its own meaning in Ultima lore. The file names, config keys (`config/gameplay/codex/*`), the save file `codex.txt` and the C++ names keep "codex" so settings and saves still work.

Opt-in (Enhanced and Modern). With `config/gameplay/codex/enabled` off, or no `codex.txt` in the patch folder, nothing is read, counted, polled or saved, and the Quest Journal is the original. Classic never opens the themed journal.

## What the player sees
The Quest Journal (key J) gets a switch at the top: Quests, Bestiary, Library, Journey.
- **Bestiary**: the Monsters group. **Library**: the Books and scrolls group and the Lore group (written lore, such as a history or a legend, goes with the books). An entry exists only after the event (a creature fought the party or died to it, a book opened, a global flag set). No "???" slots. Entry text grows by tier: `met`, `killed N`, `opened`, or any condition.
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
`<GAMEDAT>/codex.txt`, written only while the option is on and a counter is non-zero (`codex 1`, `met`, `kill`, `open`, `gold` lines). Stock Exult ignores it.

## Hooks (each is one flag test while off)
`Actor::set_target` (first contact with the party), `Actor::die` (killed by the party or Avatar), `book_mode` / `book_mode_ex`, `remove_party_items` (gold). Nothing runs per frame.

## Config
`config/gameplay/codex/enabled`, `show_stats`, `show_total`, `journey` (see `data/mui_config_keys.txt`).

## Registry block (to add to `docs/sir/registry.md` on `feature/sir-docs`)
`codex`: branch `feature/codex`, exultmsg `0x12C0-0x12FF` (0x12C0-0x12E5 used), config prefix `config/gameplay/codex/`, save file `codex.txt`, patch file `codex.txt`. The card's first proposal, 0x11D0-0x120F, was taken by world-map, void-fill and cheat-npc-names. It shares the `tooltips` block below. Key actions, intrinsics, flx.in: none.

## Existing mechanism checked (rule 13)
Autonotes (`add_gflag_text`) are flag-keyed free text and need a flag per entry (about 60 are free), so counters live in `codex.txt`. The quest expression parser and the journal tree widget are reused. `Monster_info` supplies the stat line. Item names on click (`Game_window::show_items`) stay as they are.

## Not in this batch
The ending screen's journey summary and a read intrinsic. Re-reading a book from the Library.

## Design notes
Why counters and not flags: the journal needs a per-creature kill count and a per-book opened state for several hundred entries. Autonote flags would need one flag per entry and the free range is about 60, so the engine keeps counters in a small save file and the text file only says what to show. Why tiers: an entry grows as the player learns (met, then killed N, then a stat line), so the text file holds conditions and the engine holds no creature, book or quest number. Why "no ??? slots": the Bestiary and Library show what the party has done, and an empty list is correct before any event (checked by `codex.mui`: nothing met, nothing named).
How it fits together:
- `quests/codex_defs.cc` parses `codex.txt` into entries and owns the counters. `quests/codex_defs.h` is the interface the journal and tooltip code read.
- Counters: `met[shape]` (first time a creature of that shape targets the party), `kill[shape]`, `open[shape, frame, quality]` (a book or scroll, keyed as the entry's shape, frame and quality), `gold` (party gold removed through `remove_party_items`, shape taken from `gold:`). Counters only go up. A book opened again changes nothing except its open count.
- `gumps/Mui_codex_section.cc` is the Bestiary, Library and Journey page inside the Quest Journal's split window (`Mui_quest_journal`). The tree is the journal's own widget; the detail pane shows the true tiers of the selected entry in file order.
- The stat line (`show_stats`) reads `Monster_info` (strength and the vulnerable and immune damage bits). It shows only when the entry has `stats:` and the condition holds, so a creature's numbers are never given away at first contact.
- `show_total` adds "found of total" to the group headings. Off, only found entries are counted, so the total is not revealed.
- `journey` hides the Journey switch when the option is on but the player does not want the page. Days are the game day. Places found come from the world map's visited places, and the page says "not tracked" while the map is off. Gold spent is the `gold:` shape removed from the party by usecode (shops and fees), not gold dropped or lost.
## Rich tooltips, the Bestiary and the Library
The tooltip's lore line is the first true tier text of the item's or creature's Bestiary or Library entry, and appears only when the entry is visible (the event has happened). A creature's line starts with "Bestiary:". With the option off the tooltip has no lore line. See `docs/rich_tooltips.md`.
## Mod content
The Serpent Isle Restored mod ships `codex.txt` (mod `content/codex-text`, merged to mod main 8 Dec): 67 monsters, 239 books and scrolls and 2 lore entries, with shapes from Serpent Isle. Monster entries use `met`, then habit text after a few kills, then a weakness line from the creature's vulnerable and immune bits. Book entries are a one-line summary once opened. People and places are not included. A headless check with the option on and this file shows real entries (bear met and killed: "A large, powerful bear." and "It hits hard and is tough.").
## Tests
- `tools/mui/tests/codex.mui` (headless, dummy video; 56 checks): option off reads and saves nothing; option on; nothing met lists nothing; first contact through `Actor::set_target`, a kill through `Actor::die`, tier thresholds; stat line gating by kills and `show_stats`; a book opened twice counts once as an entry; a flag unlocks lore; Journey days, kills and gold; counters survive write and reload. `run.sh` copies `tools/mui/tests/codex/codex.txt` into the throwaway mod.
- Also in the default `run.sh` set and the batch 16 ASan+UBSan run (0 reports).
## Timings
Batch 16 (head df9fe5407, 8 Dec), measured against batch 15 with the codex, tooltips and smooth movement options off and no `codex.txt`:
- Render A/B (shaded light per pixel, 960x600, 1146x480, 1720x720, four scenes): on a quiet repeat every pair was within about 3% on p50 and on CPU per shown frame (for example 1720x720 night-still 14.8 vs 15.2 ms p50, 56.4 vs 57.4 ms CPU; 960x600 day-street 7.7 vs 7.5 ms and 31.6 vs 31.1 ms). Features off cost nothing. Rows that showed more than 5% in the first, loaded pass did not repeat.
- p95 is report-only on this Mac (load 3-7 during the runs); the gate is p50 and CPU per shown frame.
- UI budget with the journal open and held: 0 repaints and 0 UI rebuilds in all 18 cells; the UI's own paint 0.1-0.5 ms p50 and 0.2-0.6 ms p95. First paint of a window 8.6-40.2 ms (the one cell over 40 ms, inventory Classic 1146x480, was 0.2 ms over). Whole-frame p50 over the limit in a few quest-journal cells matches the base within noise; the cost is the world paint already waived since batch 11.
- Bestiary, Library and tooltip frame cost with the option on and data present was not measured as a separate A/B in batch 16. A hook is a flag test and a map increment on an event; the tooltip is made on the event that shows it and removed on the next motion.
- ASan+UBSan: `codex.mui` 56/0, zero reports. `leaks --atExit`: 3 leaks, 672 B, the same as the base (upstream exit teardown).
## Known problems and limits
- clang-tidy (rule 11) reports 141 new keys on the batch's changed lines, most in `Mui_codex_section.cc` (36), `codex_defs.cc` (14) and `Mui_item_tip.cc` (16), including `bugprone-exception-escape` in a lambda at `Mui_codex_section.cc:521`. Non-blocking so far; to clean up.
- A book is identified by shape, frame and quality; a book opened by usecode without an item is keyed by the calling function (`0x10000 + function`), so entries for those depend on usecode function numbers.
- No ending-screen summary and no read intrinsic. A book cannot be re-read from the Library.
- Kills count only creatures killed by the party or the Avatar; other deaths are not counted.
- ci-macos never got a hosted runner for df9fe5407; macOS is covered by the local build, `make check` and `run.sh`.
## What's next
- Journey summary on the ending screen and a read intrinsic for usecode.
- Re-reading a book from its entry.
- People and places entries (not in the mod's first file).
- Controller-focus tooltips (see `docs/rich_tooltips.md`).
- Clean the clang-tidy findings listed above.
