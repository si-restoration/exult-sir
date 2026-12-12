# Resurrect target (cheat)
Branch `feature/cheat-resurrect`. Card: `.agents/tasks/pm/cards/cheat-resurrect.md` (James, 12 Dec: "a cheat menu option to resurrect target"). Registry block: `docs/sir/registry.md` section 32 (ids 0x1390-0x139F). Edition T.
A cheat that raises a dead NPC, party or not, from three places. It works only with cheats enabled. With cheats off nothing changes, and no new setting, data file or config key exists.
## What Exult already had (rule 13)
- `Cheat::heal_party()` raised dead party members: it moved the body to the Avatar and called `Actor::resurrect(body)`. That per-NPC step is now `Cheat::resurrect_npc()`, and `heal_party()` calls it, so there is one code path.
- The Game doctor (`gamedoctor.cc`, "Revive NPC") revives an NPC from its window. It is a repair tool with its own placement rules; the cheat does not replace it.
- `Actor::resurrect()` gives back the body's items, restores health to its maximum, clears the dead, poisoned, paralysed, asleep, protected, cursed and charmed flags, puts a party member back in the party, and stands the NPC up.
## The three entry points
| Entry point | How | Where the NPC appears |
|---|---|---|
| Key `Alt-R` (`resurrect_target`), in `data/si/defaultkeys.txt` and `data/bg/defaultkeys.txt` | A target cursor appears. Click a dead body. Esc cancels. | Where the body lies (a body in a container lands at the Avatar). |
| F2 cheat screen, NPC tool, `Resurrect` (key `R`) | Pick the NPC (Change NPC or Scroll NPCs), then `R`. | The body is moved to the Avatar's tile first, wherever it lay. |
| Themed Cheats window, Cheats > NPCs, buttons `Resurrect` and `Resurrect at home` | Select the dead NPC in the list. The buttons are on only for a dead NPC other than the Avatar. | `Resurrect`: body moved to the Avatar. `Resurrect at home`: body moved to the NPC's schedule spot for the current time. |
The window and F2 paths work when the body is far away (another town, another map): the body is found through `gwin->get_body()`, and if its superchunk has not been read yet the world is scanned, as the Game doctor does.
## What happens
1. Refused with a message line when cheats are off ("Cheats are off"), the object is not an NPC or is the Avatar ("Not an NPC"), the NPC is not dead ("Not dead"), or no body exists ("No body found"). Clicking something that is not a body says "That is not an NPC's body".
2. The body is taken out of any container, and moved to the chosen spot (not for the key: it stays where it lies).
3. `Actor::resurrect(body)` raises the NPC there, with items back and full health.
4. An NPC who is not in the party gets `update_schedule()` for the current three-hour period, so the schedule restarts: the NPC walks to, or is placed at, the spot the schedule gives. A party member follows the Avatar.
5. The message line says "<name> is alive again".
`Resurrect at home` uses the schedule list the NPC has (the engine's own lookup refuses dead NPCs, so the list is read directly). An NPC with no schedule, or in the party, is raised beside the Avatar instead.
## Limits and warnings
- It is a cheat: it checks no plot flag. Raising a character who died in the story (for example one killed in a quest scene) can confuse quests: their usecode may still treat them as dead, and flags set on death stay set.
- The Avatar (NPC 0) cannot be raised from here. Monsters with no NPC number are not NPCs and have no body that maps to one.
- A body that was destroyed (burnt, deleted with the cheat delete key) cannot be raised: "No body found".
## Strings and keys
Ids 0x1390 "Resurrect", 0x1391 its help, 0x1392 "%s is alive again", 0x1393 "Not dead", 0x1394 "No body found", 0x1395 key text "Resurrect target", 0x1396 "That is not an NPC's body", 0x1397 "Resurrect at home", 0x1398 "Cheats are off", 0x1399 "Not an NPC". Key action `RESURRECT_TARGET` (`keys.cc`), default `Alt-R`; no other default used it. No config keys.
## Tests
- `tools/mui/tests/cheat-resurrect.mui` (run by `tools/mui/tests/run.sh`): kills a non-party townsperson (NPC 67, 169 tiles from the Avatar), checks the refusals (alive, the Avatar, a bad number, cheats off), raises her at the Avatar, at home and in place, and raises her through the themed window's two buttons. Each time it expects alive, the body gone, her place (near the Avatar or within 3 tiles of her schedule spot) and her schedule for the time of day.
- The selftest commands added for it: `cheats-enabled`, `npc-kill`, `expect-npc-body`, `resurrect-npc`, `expect-npc-schedule`, `expect-npc-home`.
## Timing and sanitisers
A click or key press does one body move and one resurrect. No per-frame work, no thread, no render change: rules 9 to 11 are measured at integration.
## What's next
An F2-less "resurrect" for monsters is not planned. An upstream PR of the `Cheat::resurrect_npc` extraction is possible after James's OK.
