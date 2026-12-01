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
