# Quest Journal: Data Format and Engine Core
## Overview
The Quest Journal lists the quests of a game: who gave each one, what it is, and whether it is not started, started, completed or failed. The engine knows no game. It reads one data file, `quests.txt`, that a mod (or a game's data pack) ships in its patch folder, and decides each quest's state from conditions written in that file.
This page covers the data format, the state rules, the save file and the config key. The window that shows the quests is described in [modern_ui.md](modern_ui.md).
**Off by default:** with no `quests.txt` nothing is read, polled or written, and no `questlog.txt` is added to saves.
---
## Table of Contents
1. [Where the File Lives](#where-the-file-lives)
2. [Format](#format)
3. [Expressions](#expressions)
4. [Calls](#calls)
5. [State Rules](#state-rules)
6. [The Save File](#the-save-file)
7. [Config Key](#config-key)
8. [Errors](#errors)
9. [Example for a Mod](#example-for-a-mod)
10. [Example for Black Gate](#example-for-black-gate)
11. [The static() Caveat](#the-static-caveat)
12. [Files and Tests](#files-and-tests)
---
## Where the File Lives
`<PATCH>/quests.txt`, where `<PATCH>` is the patch folder of the running game or mod (for a mod, its `data` folder). The file is read when a game is started or a save is restored. If the patch path is not defined or the file does not exist, the journal is not available.
The engine ships no quest file for Black Gate or Serpent Isle. Each mod brings its own. When two files define the same quest id (see below), the later definition replaces the earlier one.
---
## Format
Line-oriented text.
- `#` starts a comment that runs to the end of the line. `\#` is a literal `#`.
- Blank lines are ignored.
- A block starts with `quest ID`. The id is lower-case letters, digits and `_` (`[a-z0-9_]+`) and must be unique. A later block with the same id replaces the earlier one where it stood. A block that fails to parse never replaces a good one.
- Each following line is `key: value`. Keys are case-insensitive.
- A value that needs more room continues on the next lines. A continuation line starts with whitespace, then `+`. The pieces are joined with one space. A comment line between continuation lines does not end the value.
```
quest hawk_tales                       # id
  title:      Hawk's Tales             # required
  giver:      40                       # NPC number, optional (none = no portrait and no giver line)
  region:     Moonshade                # free text, optional ("Elsewhere" in the window if missing)
  kind:       side                     # main or side, optional (missing = side); the journal lists Main quest first
  heard:      flag(1555) or flag(1556) # becomes known (Not started). Missing = known from the start
  started:    flag(1555)
  completed:  flag(1557)
  failed:     npcflag(40, 4) and not flag(1557)
  text.known:     ...                  # shown in the matching state
  text.started:   ...                  # missing = text.known
  text.completed: ...                  # missing = text.started
  text.failed:    ...                  # missing = text.started
  step: flag(1555) => Hear the second tale   # zero or more, in order
  step: flag(1556) => Hear the third tale
  final.completed: Heard all three tales     # optional one-liner for Completed
  final.failed:    ...                       # optional one-liner for Failed
```
| Key | Meaning |
|---|---|
| `title` | The quest's name. Required. |
| `giver` | The NPC number of the person who gave the quest. Decimal or `0x` hex (a leading zero is still decimal). |
| `region` | Where it belongs, shown as a filter. |
| `kind` | `main` or `side` (missing = `side`). The journal lists the Main quest group first and open, and Side quests below. |
| `heard`, `started`, `completed`, `failed` | Conditions, see [Expressions](#expressions). A missing one is never true, except that a missing `heard` means the quest is known from the start. |
| `text.known`, `text.started`, `text.completed`, `text.failed` | What the Avatar knows in that state. A missing `text.failed` or `text.completed` falls back to `text.started`, and a missing `text.started` falls back to `text.known`. Write each text so it says only what the Avatar knows at that point. |
| `step` | `expression => text`. Zero or more, in order. While a quest is started, the last step whose expression is true is the current step. The steps before it are the "steps so far". |
| `final.completed`, `final.failed` | A one-line result for the finished quest. |
Each key may appear once per quest, except `step`. An unknown key is an error.
---
## Expressions
Operands are integers. A decimal or `0x` hex number, or a call (see below). A bare number or call is true when it is not zero. A leading `-` is allowed on a number (`-359`).
From the lowest precedence to the highest:
| Level | Operators |
|---|---|
| or | `or`, `\|\|` |
| and | `and`, `&&` |
| not | `not`, `!` (prefix) |
| comparison | `==`, `!=`, `<`, `<=`, `>`, `>=` (left to right) |
| primary | number, `( expression )`, call |
`not` binds more loosely than a comparison, so `not flag(1) == 0` means `not (flag(1) == 0)`. `and`, `or`, `not`, `&&`, `||` give 0 or 1. There is no arithmetic. Words are case-insensitive. Nesting is limited to 64 levels.
`and` and `or` short-circuit: the right side is not evaluated when the left side decides the result. Put the cheap call first, so `have()` only runs when it is needed.
---
## Calls
| Call | Value |
|---|---|
| `flag(N)` | Global flag N (0 or 1). Out of range gives 0. |
| `npcflag(NPC, F)` | Object flag F of the NPC with that number (`objs/flags.h`: dead = 4, in_party = 6). 0 if the NPC does not exist. |
| `have(SHAPE[, FRAME[, QUALITY]])` | How many of the item the party holds (the Avatar and the members, containers included). A missing FRAME or QUALITY means any (-359), as for `UI_count_objects` with the party (-357). |
| `static(N)` | The integer in global usecode static slot N. 0 if unset, out of range or not an integer. See [The static() Caveat](#the-static-caveat). |
Arguments are expressions, so `flag(static(3))` is allowed, but there is no arithmetic.
---
## State Rules
A quest is in one of five states: unknown (not in the journal), known (Not started), started, completed or failed. Completed and failed are final.
Each time the journal is evaluated, for each quest that is not final:
1. `completed` is evaluated. If true, the quest is completed.
2. Otherwise `failed`. If true, the quest is failed.
3. Otherwise, if the quest is not yet started, `started`. If true, the quest is started.
4. Otherwise, if the quest is not yet known, `heard` (true when missing). If true, the quest is known.
A true `completed` or `failed` also means the quest was known and started. If both are true on the same pass, completed wins.
State only moves up: unknown, known, started, then completed or failed. **The conditions are inputs only.** Some games clear a flag later, and a flag that goes back to 0, an item that is given away, or an NPC who is revived does not take a quest back. The first final state reached is kept; a second one is ignored.
Every change records the game day and a sequence number that rises with each change, so the window can sort by "Recently changed". The day is `Game_clock::get_day()`, the same number the cheat screen shows as "Day N".
**When the journal is evaluated:** when a game is started or restored, when the game clock moves (at most once every 5 game minutes), and before a save is written. Without a `quests.txt` none of this happens.
---
## The Save File
`<GAMEDAT>/questlog.txt` is saved with the game, in the same way as `notebook.xml`. It is written only when the journal is available, so a game without a `quests.txt` has no such file and saves are unchanged. The file is cleared when a game is started or restored, and read after the world is loaded.
```
# quest journal log: id|state|day|seq
hawk_tales|started|12|3
```
One line per quest that is known: `id|state|day|seq`. `state` is `known`, `started`, `completed` or `failed`. `day` is the game day of the last change, or `-1` when it is not known. Lines that start with `#` and blank lines are ignored; a bad or repeated line is skipped and reported on stderr.
- An id in the file that is not in `quests.txt` is kept and written back unchanged, so removing a quest from a mod and putting it back does not lose the player's progress.
- A missing file is not an error. When a game already past day 0 is restored from a save made before the journal (no `questlog.txt`, but a `quests.txt` is present), the first evaluation derives the states from the world and records the day as `-1` (unknown). A new game starts at day 0 and records real days.
---
## Config Key
`config/gameplay/quest_journal_show_all` (`yes` or `no`, missing = `no`). With `no`, a quest appears in the window only when the Avatar has heard of it. With `yes`, every quest in the file is shown with its text for the Not started state. The code reads it through `Quest_log::show_all()`.
---
## Errors
A mistake in `quests.txt` never stops the game. Each problem is printed once on stderr as `Quest journal: quests.txt:LINE: message`, and **only the quest that has the mistake is skipped**; the others load. Problems that are reported include a bad or missing id, a missing title, an unknown key, a repeated key, a malformed expression (with what was expected), a `step` without `=>`, and text before the first `quest` line. The first problem in a block is the one reported.
---
## Example for a Mod
A mod that adds a quest with its own flags (the numbers are the mod's):
```
# quests.txt in the mod's data folder
quest lost_lute
  title:    The Lost Lute
  giver:    40
  region:   Moonshade
  heard:    flag(1780)                            # the bard has asked
  started:  flag(1781)                            # the Avatar agreed
  completed: flag(1783)                           # the lute is returned
  failed:   npcflag(40, 4) and not flag(1783)     # the bard died first
  text.known:
      + A bard has lost his lute and is looking for someone
      + who will help.
  text.started:
      + The lute was last seen near the harbour.
  text.completed:
      + The bard has his lute again.
  text.failed:
      + The bard is dead. The lute no longer matters to him.
  step: flag(1781) => Look near the harbour
  step: have(641, 2) => Take the lute back to the bard
  final.completed: Returned the lute
  final.failed:    The bard died
```
`have(641, 2)` is true while the party carries a shape 641, frame 2 item. A `step` expression does not change the quest's state; it only picks which line the window shows as the current step.
---
## Example for Black Gate
The Black Gate usecode names a few global flags in `Usecode_machine` (`usecode/ucmachine.h`). This is an illustrative file, not one the engine ships. A real catalogue should check each flag against the game's own usecode.
```
quest trinsic_stable_key
  title:   The Stable Key
  region:  Trinsic
  heard:   flag(0x3d)                  # have_trinsic_password
  started: flag(0x3d)
  completed: flag(0x3c)                # found_stable_key
  text.known:
      + The Avatar has a password for Trinsic.
  text.started:
      + Trinsic has a locked stable. The password will not open it.
  text.completed:
      + The key to the stable is found.
```
---
## The static() Caveat
`static(N)` reads a global usecode static. The compiler (ucc) assigns the slots when it compiles, so **N is not stable across recompiles** of a usecode. A catalogue should prefer flags. If it uses `static(N)`, read N from the compiled symbol table and pin it with a test that fails when the slot moves.
---
## Files and Tests
| File | Role |
|---|---|
| quests/quest_expr.{h,cc} | Tokeniser, parser and evaluator, and the `Quest_world` interface (`flag`, `npcflag`, `have`, `static_int`). |
| quests/quest_defs.{h,cc} | Parser of the file format into `Quest_def`s, with per-quest error reports. |
| quests/quest_state.{h,cc} | The monotone state, the day and sequence, and the `questlog.txt` text. |
| quests/quests_test.cc | Unit tests (`make -C quests check`): every operator and the precedence, short circuit (a world that counts calls), malformed input, continuation lines, the text fallback chain, the monotone rules, duplicate ids and an empty file. |
| questlog.{h,cc} | `Quest_log`, the engine side: the world adapter (global flags, NPC flags, the party's `count_objects`, `Usecode_machine::get_static_int`), reading `quests.txt`, the clock poll, and the save file. |
The three files in `quests/` use no game or SDL types, so the format can be tested without a game.
