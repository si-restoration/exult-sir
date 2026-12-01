# Quest Journal hints

Optional hint lines under the current step of a quest in the themed Quest Journal. Off by default, read only when the option is on and `quest_hints.txt` exists. Classic is untouched (it has no Quest Journal). Card: `.agents/tasks/pm/cards/journal-hints.md` (mod repo). Code: `quests/quest_hints.{h,cc}`, `Quest_log::hint_for` (`questlog.cc`), the details pane of `gumps/Mui_quest_journal.cc`.

## Behaviour

- Option `config/gameplay/quest_journal_hints` (`no`/`yes`, default `no`; Options, Menus & Conversations, "Quest hints").
- With the option off, or no `<PATCH>/quest_hints.txt`: the journal is the same as without this feature, the file is not opened, and nothing is added to `questlog.txt` (its format is unchanged; the hints use the start day it already stores).
- With both: a quest that is **Known or Started** shows one hint in the details pane, under the current step, headed "Hint" and drawn in the `hint` colour role. Completed and failed quests show none. A quest with no block in the file shows none and raises no error. A block for a quest that is not in `quests.txt` is ignored.
- Main and Side quests show hints alike; it is the details pane, not the tree row.
- Works with keys alone and at the standard window size.

## Why a second file

`docs/quest_journal.md` skips a whole quest on an unknown key, so a `hint` key in `quests.txt` would make an older engine drop every quest that carries one. A separate file is ignored by an engine without this feature. The stage names reuse the conditions already in `quests.txt` (the current step is `Quest_def::current_step`, the last step line whose expression is true). There is no new condition syntax: a hint is keyed by the state and step that quest file already gives.

## Format

```
# comment ("\#" is a literal #)
reveal: 1 3                          # optional, once, before any block

hints hawk_tales                     # quest id, as in quests.txt
  hint: known/nudge       => Hawk likes an audience.
  hint: started/nudge     => Sit with Hawk again another day.
  hint: started/direction => His next tale comes on a later visit,
  + some hours after the last.       # continuation, as in quests.txt
  hint: started/answer    => Talk to Hawk again once a few hours have passed.
  hint: step:2/nudge      => The second tale needs a quiet hour.
```

- **Stage**: `known` (Not started), `started` (Started, no step true yet), `step:N` (the Nth `step:` line of the quest is the current one, N from 1).
- **Tier**: `nudge` (where to look), `direction` (the next concrete step), `answer` (what to do).
- **Reveal**: the nudge shows at once. The direction tier shows after `reveal` day 1 and the answer tier after day 2, counted in whole game days since the quest last changed state (the day in `questlog.txt`). Defaults `1 3`. A quest whose day is not known (a save made before the journal) shows the nudge only.
- **Pick**: the highest revealed tier of the stage the quest is in. A stage with no revealed tier falls back to the nearest earlier stage that has one (known < started < step:1 < step:2 ...), then to nothing.
- A bad line prints once on stderr as `Quest hints: quest_hints.txt:LINE: message` and only that hint is skipped (a bad block header skips its block; a repeated stage and tier keeps the first; a repeated block replaces the earlier one).

## Choices made without James (assumed, James to confirm)

1. Reveal is by game days, from the day already stored. No new save data.
2. Reading a hint costs nothing; there is no button, all revealed tiers are shown as one line (the highest).
3. The hints option sits beside the spoiler toggle `quest_journal_show_all` and does not replace it.
4. Separate `quest_hints.txt` (James, 29 Nov).
5. Three tiers per stage, as in the mod's draft text.
6. Known quests show hints too (the mod's text has `known` stages). The 29 Nov card text said Started only.
7. The step part of a stage counts days since the quest's state last changed, not since the step began (only the state change day is stored). A quest that sat Started for a long time shows the answer tier as soon as it reaches a new step. Storing the day of each step would need new save data.

## Tests

- `quests/quest_hints_test` (in `make check`): parse, stages, tiers in order, reveal line, bad lines, empty file, BOM, CRLF, a 20 000-block file and a 200 KB line.
- `tools/mui/tests/hints.mui` (in `run.sh`; fixture `quests/mui/quest_hints.txt`): the hint is absent with the option off and with it on before the quest is known; the nudge, direction and answer tiers on days 10, 11 and 13; the step 2 hint after flag 1994; a hint in a Side quest; none for a quest with no block, an unheard quest, an unknown id, or a completed quest; the open journal shows the hint; keys alone.
- With the fixture file present in every `uicq` run, the other journal scripts and the screen matrix run with the option off, so they prove the journal is unchanged.
