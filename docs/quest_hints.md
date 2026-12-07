# Quest Journal hints
Optional hints under the details of a quest in the themed Quest Journal: **Hint 1**, **Hint 2** and **Solution** for the stage the quest is in, each hidden until the player reveals it. Off by default, read only when the option is on and `quest_hints.txt` exists. Classic is untouched (it has no Quest Journal). Card: `.agents/tasks/pm/cards/journal-hints.md` (mod repo). Code: `quests/quest_hints.{h,cc}`, `Quest_log::hints_for` and `reveal_hint` (`questlog.cc`), the details pane of `gumps/Mui_quest_journal.cc`.
## Behaviour
- Option `config/gameplay/quest_journal_hints` (`no`/`yes`, default `no`; Options, Menus & Conversations, "Quest hints").
- With the option off, or no `<PATCH>/quest_hints.txt`: the journal is the same as without this feature, the file is not opened, and no hint data is saved.
- With both: a quest that is **Known or Started** shows a "Hints" heading at the end of its details, then one entry per hint its current stage has, in order: Hint 1 (the nudge tier), Hint 2 (direction), Solution (answer). Each entry shows its label and "Click to reveal". A click, Enter or Space on the focused entry, or pad A reveals its text, drawn in the `hint` colour role.
- **In order** (James, 2 Dec): an entry is locked ("Reveal the one above first") until the one above it is revealed. A stage that lacks a tier simply has no entry for it; the next one follows the last shown.
- **No time gating**: the game is non-linear, so days do not unlock anything. The hints are there as soon as the quest is shown (quests still show only once given).
- **Stages**: a quest's stage is `known`, `started` (no step true yet) or `step:N`. When the stage changes, the new stage's hints start hidden. Reveals are kept per quest, stage and tier, so a quest that goes back to an earlier stage (a flag cleared) shows what was revealed there.
- Completed and failed quests show no hints. A quest with no text for its stage shows no Hints heading and no entries, and raises no error. A block for a quest that is not in `quests.txt` is ignored.
- Main and Side quests show hints alike. Focus moves onto the entries with Tab or the pad directions, and the details pane scrolls to the focused one.
## Save data
`<GAMEDAT>/qhints.txt`, one line per quest and stage: `id|rank|mask`. `rank` is 0 known, 1 started, 1+N step:N; `mask` bit 0 Hint 1, bit 1 Hint 2, bit 2 Solution. It is written with `questlog.txt` before a save, and only when at least one hint was revealed; the save gets its flex or zip entry only when the file exists. A save with no reveals is byte-identical to one made without this feature. Stock Exult ignores the entry. Registry: `docs/sir/registry.md` section 7 (branch `feature/sir-docs`).
## Why a second file
`docs/quest_journal.md` skips a whole quest on an unknown key, so a `hint` key in `quests.txt` would make an older engine drop every quest that carries one. A separate file is ignored by an engine without this feature. The stage names reuse the conditions already in `quests.txt` (the current step is `Quest_def::current_step`, the last step line whose expression is true).
## Format (unchanged from the first version, so the mod's drafted lines load as they are)
```
# comment ("\#" is a literal #)
reveal: 1 3                          # optional; read and ignored (the old day gate)
hints hawk_tales                     # quest id, as in quests.txt
  hint: known/nudge       => Hawk likes an audience.
  hint: started/nudge     => Sit with Hawk again another day.
  hint: started/direction => His next tale comes on a later visit,
  + some hours after the last.       # continuation, as in quests.txt
  hint: started/answer    => Talk to Hawk again once a few hours have passed.
  hint: step:2/nudge      => The second tale needs a quiet hour.
```
- **Stage**: `known` (Not started), `started` (Started, no step true yet), `step:N` (the Nth `step:` line of the quest is the current one, N from 1).
- **Tier**: `nudge` = Hint 1 (a cryptic tip), `direction` = Hint 2 (the next concrete step), `answer` = Solution (what to do).
- **Fallback**: a stage with no text for a tier uses the nearest earlier stage that has one (known < started < step:1 < step:2 ...), then shows no entry.
- **`reveal: D A`**: still parsed and checked (a bad or repeated line is reported as before), so old files load; it changes nothing.
- A bad line prints once on stderr as `Quest hints: quest_hints.txt:LINE: message` and only that hint is skipped (a bad block header skips its block; a repeated stage and tier keeps the first; a repeated block replaces the earlier one).
## Decisions
1. Labels "Hint 1", "Hint 2", "Solution", revealed in order (James, 2 Dec).
2. Manual reveal, no day gating (James, 2 Dec: the game is non-linear).
3. Separate `quest_hints.txt` (James, 29 Nov).
4. Reading a hint costs nothing in play (assumed, James to confirm).
5. The hints option sits beside the spoiler toggle `quest_journal_show_all` and does not replace it (assumed, James to confirm).
6. Known quests show hints too, from their `known` stage (assumed, James to confirm).
## Tests
- `quests/quest_hints_test` (in `make check`): parse, stages, all tiers at once, fallback, `stage_rank`, the ignored reveal line, the reveal set and its save text (round trip, bad lines), bad hint lines, empty file, BOM, CRLF, a 20 000-block file and a 200 KB line.
- `tools/mui/tests/hints.mui` (in `run.sh`; fixture `quests/mui/quest_hints.txt`): nothing with the option off; all three texts with it on and none revealed, also 30 game days later; collapsed entries with the later two locked; a click on a locked entry does nothing; a click reveals Hint 1, Return on the focused Hint 2 reveals it, pad A reveals the Solution; every control reached by the pad directions; revealed stays revealed when reopened; a new stage starts hidden; a save and restore keeps the reveals made before the save and drops one made after; the earlier stage's reveals come back with that stage; a Side quest; no entries for a quest with no text, an unheard quest, an unknown id, a completed quest; keys alone; Classic opens nothing. Shots in Modern and Enhanced: collapsed, Hint 1, all revealed.
- With the fixture file present in every `uicq` run, the other journal scripts and the screen matrix run with the option off, so they prove the journal is unchanged.

# Design notes: why it works this way, what it costs, where it stops
This part is the post-merge design doc (studio model step 5). It follows the layout of the shaded light document (`docs/shaded_light.md` on `feature/shaded-light-clean`). The sections above say what the feature does and how the data looks. These say why, and give the measurements.
Feature branch `feature/journal-hints`. Integrated in batch 8 (a test-harness fix followed in batch 10). Related: [quest_journal.md](quest_journal.md), the window and the quest file the hints hang from.
## How it works, in one pass
1. `Quest_log::hints_for(def, texts)` returns the texts of the quest's current stage, one per tier, and the stage's rank (0 known, 1 started, 1+N for `step:N`). It returns nothing unless the option is on and the quest engine is available.
2. On its first call with the option on, it looks for `<PATCH>/quest_hints.txt` once (`hints_tried`) and parses it into a `Quest_hints` object. Later calls only look up a map. `clear()` resets the flag, so a new game re-reads the file.
3. The details pane of `gumps/Mui_quest_journal.cc` builds one row per tier. A click, Enter, Space or pad A calls `Quest_log::reveal_hint(def, rank, tier)`. That sets a bit in a per-quest, per-stage mask, which is saved as `qhints.txt`.
4. Order is enforced in the window. A tier whose predecessor is hidden shows "Reveal the one above first" and ignores activation.
The parser (`quests/quest_hints.{h,cc}`, 376 lines) has no engine or SDL includes, like `quest_defs.h`. `quest_hints_test` runs it on its own in `make check`.
## Design choices
**A sidecar file, not new keys in `quests.txt`.** `quests.txt` skips a whole quest on an unknown key. A hint key would make any older engine drop every quest that carries one. James chose the sidecar on 29 Nov. An engine without this feature never opens the file.
**Manual reveal, in order, no clock.** The first design stepped hints up with game days since the quest started. James (2 Dec) replaced it: Serpent Isle is non-linear, so days say nothing about what the player has done. The tiers are now Hint 1, Hint 2 and Solution, and the player opens each by hand, in order. The stage comes from the quest's own state and current step (`Quest_def::current_step`), so there is no new condition language.
**The data format did not change.** The mod's drafted file loads as written. `reveal: D A` is still parsed (a bad line is still reported) and ignored, so an old file loads without edits.
**Reveals belong to a stage.** They are stored per quest, stage and tier. A quest that goes back to an earlier stage (a flag cleared) shows what the player had opened there. A new stage starts hidden.
**Save data is a sidecar and only when needed.** `qhints.txt` is written only when a hint was revealed, and the save gets its entry only when the file exists. A save with no reveals is byte-identical to one without the feature. Stock Exult ignores the entry.
**Off by default and quiet.** With the option off, or with no file, nothing is read, drawn or saved. Every other journal script also runs with the fixture file present and the option off, which proves the journal is unchanged.
**The option sits beside the spoiler toggle.** `config/gameplay/quest_journal_hints` does not replace `quest_journal_show_all`. Both can be on. (Assumed, James to confirm.)
## Config keys, ids and files
| What | Where |
|---|---|
| Option | `config/gameplay/quest_journal_hints` (`no`, `yes`; default `no`), in `data/mui_config_keys.txt` |
| Data | `<PATCH>/quest_hints.txt`. The mod's file is `mod/serpent_restored/src/quest_hints.txt` (55 quest blocks, 393 hint lines on 6 Dec) |
| Save | `<GAMEDAT>/qhints.txt` (`id|rank|mask`), registry `docs/sir/registry.md` section 7 |
| Strings | exultmsg 0xEB0 Hints, 0xEB1 option label, 0xEB2 help, 0xEB3 Hint 1, 0xEB4 Hint 2, 0xEB5 Solution, 0xEB6 Click to reveal, 0xEB7 Reveal the one above first. 0xEB8-0xEBF are free |
| Theme | colour role `hint` in both built-in themes, with a compiled-in fallback |
No key action, intrinsic or `flx.in` entry.
## Timings against the budget
Hints are UI text (a rule 12 pass: the parser and stage lookup are plain functions over text and integers). Nothing runs per frame, and nothing runs while the journal is closed. The file is read once per game and looked up when a quest row is built. The journal's own five game-minute poll is untouched.
Rule 9's UI budget applies to the journal as a whole. The batch 8 measurement (UI frame counter, bench lock held, A/B against batch 7, with the fixture file present and the option off for the existing scripts) gave:
| Budget | Limit | Quest Journal, batch 8 |
|---|---|---|
| Whole frame p50/p95, 960x600 | 16 / 25 ms | 10.5-10.6 / 11.0-11.7 ms |
| Whole frame p50/p95, 1146x480 | 14 / 25 ms | 10.0 / 10.4-15.1 ms |
| Whole frame p50/p95, 1280x800 | 20 / 40 ms | 15.2-15.3 / 16.4-17.6 ms |
| UI paint p50 / p95 | 1 / 2 ms | 0.1-0.2 / 0.1-0.2 ms |
| First paint | 40 ms | 10.5-18.1 ms |
| Repaints while held | 0 | 0 |
The one flagged cell (1146x480 Enhanced, p95 15.1 ms) had a p50 equal to the base. The 2-run recheck showed noise.
The measured scripts did not reveal a hint, so these numbers cover the journal with hints off. The cost of showing a hint is one more row of wrapped text in the details pane. It repaints on a reveal and on focus moves, like any journal row.
Other checks (batch 8): `hints.mui` 68 pass 0 fail, also under ASan and UBSan with zero reports. `quest_hints_test` in `make check`. `leaks --atExit`: no new root. `clang-tidy` is part of the batch's 254 new style warnings (no bugprone or analyzer finding in the hints code).
## Known problems and limits
- `quests/module.mk` filters out only `quests_test.cc` from its wildcard. If that file were used to build the library, `quest_hints_test.cc` (which has its own `main`) would be picked up. Nothing includes it today. Fix when `module.mk` is next touched.
- The stock-unchanged proof for the option-off path is the `<none>` assertions plus the code path. There is no byte comparison of option-off shots against a build without the file.
- `Mui_quest_journal.cc` is a likely conflict point with `feature/world-map` (both change the details pane and `Row`).
- The mod's `quests.txt` and `quest_hints.txt` must agree on stage names. `step:N` counts the `step:` lines of the quest in order, so inserting a step shifts the hint stages after it.
- Completed and failed quests show no hints, even if the player never opened them.
- Still assumed, James to confirm: reading a hint costs nothing in play; the option sits beside `quest_journal_show_all`; Known quests show their `known` hints.
- The hint texts are the Mod stream's content. They are checked against the usecode in `.agents/tasks/pm/journal-hints-text-report.md` (local). Retail-only quests carry CHECK lines there.
## What's next
These are possibilities. None is scheduled.
- A "reveal all for this stage" action, if players ask (not designed).
- A unit test that loads the mod's real `quest_hints.txt` against its `quests.txt`, to catch a stage name that no longer exists.
## Credits
- **The Exult team.** The quest journal sits on Exult's gump manager and data-file readers. The `quests.txt` line style (comments, `+` continuation) is reused.
- **Layout.** This section follows the layout of the shaded light document.

