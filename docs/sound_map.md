# Sound Map: replacing sound effects from a mod
## Overview
A game or mod can give Exult its own sound effects and say where they play, without any change to the usecode or the engine. Two things make it work:
1. Loose sound files in `<PATCH>/sfx/NNN.wav`. A file named after a sound number replaces that number in the stock sound pack (this is the loose override that Exult already has).
2. A table, `<PATCH>/sound_map.txt`, that says which sound number to play for which situation. This is what lets one number (for example 12, shared by a dart board and many other things) sound different in different places, and lets a sound that has no number at all (turning a spell book page) play.

`<PATCH>` is the game's or mod's patch folder, the same one used for other patch files, so the feature works for Black Gate, Serpent Isle and any mod.

With no `sound_map.txt` nothing changes. Every sound plays the number the engine chose, exactly as before.
## Table of Contents
1. [File format](#file-format)
2. [Events](#events)
3. [Keys](#keys)
4. [Which rule wins](#which-rule-wins)
5. [Volume categories](#volume-categories)
6. [usecode_call](#usecode_call), [usecode_click](#usecode_click), [item_say](#item_say)
7. [Examples](#examples)
8. [Black Gate and Serpent Isle](#black-gate-and-serpent-isle)
9. [Choosing original or mod sounds](#choosing-original-or-mod-sounds)
10. [Loading and error handling](#loading-and-error-handling)
11. [Debugging](#debugging)
12. [Compatibility notes](#compatibility-notes)
---
## File format
One statement per line. A `#` starts a comment, either on its own line or after whitespace at the end of a line. Blank lines are ignored. Keywords and keys are lower case. Numbers are decimal or `0x` hex.

| Statement | Meaning |
|---|---|
| `version 1` | Optional. Only version 1 exists. |
| `name <text>` | Optional. A display name for the mod's sounds, shown in the Options menu. |
| `game bg\|si\|any` | Optional. The file is ignored in the other game. Default `any`. |
| `define wclass <name> <shape>...` | A named list of weapon shapes. |
| `define armour <name> <shape>...` | A named list of armour shapes. |
| `define surface <name> <shape>...` | A named list of target shapes (monsters or NPCs), for example everything made of flesh. |
| `rule <key>=<value>... -> <target> [volume=<percent>] [gap=<seconds>] [category=<name>]` | A rule. |

A rule needs an `event=` key. `<target>` is a sound number, a list of sound numbers separated by commas with no spaces (one is picked at random each time, never the same one twice in a row), or `none` to play nothing. `gap=<seconds>` (1 to 3600) lets the rule play at most once in that time, however often it matches; a match inside the gap plays nothing, not even the stock sound. `volume` is a percentage of the volume the engine would have used (1 to 400, default 100, never above the mixer maximum). `category` puts the sound in one of the [volume categories](#volume-categories) instead of the default for its event.

A sound number is the number in the running game. Serpent Isle numbers are used in Serpent Isle and Black Gate numbers in Black Gate.

A target number must have a loose `sfx/NNN.wav` file or exist in the stock sound pack. A rule with another target is dropped when the file loads, with a message, so a half finished mod does not play silence.
## Events
| `event=` | When it happens |
|---|---|
| `usecode` | Usecode calls `UI_play_sound_effect`. |
| `usecode_item` | Usecode calls `UI_play_sound_effect2` (a sound at an item). Books use this. |
| `script` | A usecode script runs its sound opcode. |
| `egg` | A sound egg is triggered. |
| `shape_sfx` | A shape with a sound in `shape_info` plays it. |
| `swing` | A weapon is swung or fired, or a monster attacks. Also asked when the game has no sound for the attack (the stock number is -1), and then plays only if a rule matches. |
| `hit` | A blow lands. Also asked for bare-handed and natural blows, which have no stock hit sound (the stock number is -1), and then plays only if a rule matches. |
| `hit_layer` | Played in addition to `hit`. Stock plays nothing here, so it can add, for example, an armour sound. |
| `deflect` | Armour stops a blow. |
| `gump_open` | A container, paperdoll, stats or spell book window opens. |
| `gump_close` | A window closes. Stock plays nothing, except for the checkmark button. |
| `page_turn` | A page of a spell book or a book is turned. Stock plays nothing. |
| `engine` | Other numbered sounds the engine chooses itself (drag and drop, schedules such as forging and weaving, thunder, earthquakes, ambient sounds, monster spells). |
| `usecode_click` | A usecode function asked the player to click on something (`click_on_item`) and the click returned an object. See [usecode_click](#usecode_click). |
| `item_say` | A text bubble is shown over an object, by the `item_say` intrinsic or the script `say` opcode (a bark, a meow). Plays no sound by itself. See [item_say](#item_say). |
| `usecode_call` | The engine enters usecode function `fn`. Plays no sound by itself; a rule gives it one. See [usecode_call](#usecode_call). |
| `any` | Matches every event. The least specific rule. |

`hit_layer`, `gump_close` and `page_turn` have no stock sound, so they play only when a rule matches.
## Keys
All keys are optional except `event`. A rule matches when every key it names equals what the engine knows about the sound. A key the engine does not supply for an event never matches a rule that names it.

| Key | Meaning |
|---|---|
| `sfx` | The number the engine was about to play. |
| `shape`, `frame` | The shape and frame of the object the sound belongs to (the item for usecode and eggs, the attacker for a swing). |
| `fn` | The usecode function that is running (decimal or hex). For scripts, the function that started the script. |
| `weapon`, `ammo` | Weapon shape, and the ammunition shape when there is one. For a monster fighting bare handed, `weapon` is the monster's own shape. |
| `wclass` | A `define wclass` name that contains the weapon. |
| `target` | Shape of the thing that was hit. |
| `surface` | A `define surface` name that contains the target shape. |
| `armour` | A shape number, or a `define armour` name. The worn armour that protects the target (torso, then left hand, head, legs; the first that has an armour value). |
| `gump` | `container`, `paperdoll`, `stats`, `combat_stats`, `spellbook`, `spellscroll`, `jawbone`, `book`, `scroll`, `sign`, `notebook`, or a gump shape number. |
| `tx`, `ty` | Tile of a sound egg. Give both. |
| `dir` | `next` or `prev`, for page turns. |
| `site` | Which engine call asked for the sound, for sounds whose number is shared. One of the names in the table below. |
### Sites
`site` names the place in the engine that asked for a sound whose number is shared with other places. It is known for `engine`, `deflect` and `script` sounds.
| `site=` | Where |
|---|---|
| `gump_button` | A button of a window is pushed. |
| `pickup_refused` | An object that cannot be picked up (too heavy or fixed). |
| `drop_refused` | A drop that is refused (too heavy, into itself, off screen, no room). |
| `drop_gump` | An object set down in a window. |
| `drop_map` | An object set down on the ground. |
| `ready_drop` | A readied item dropped to the floor for lack of room. |
| `schedule` | A character at a schedule task: the forge, the loom, mining, the trough, and setting things down at work. |
| `guard_hammer` | The hammer swing of a guard on patrol (a `script` sound the engine starts itself). |
| `deflect_actor` | A blow that does no damage to a character. |
| `deflect_object` | A blow that does no damage to an object. |
Explosions and homing missiles are `engine` events too, with the shape of the explosion or projectile in `shape`.
## Which rule wins
The most specific matching rule wins. Each key has a weight, and one heavier key always beats any number of lighter ones:

| Weight | Keys |
|---|---|
| 512 | `tx` with `ty` |
| 256 | `fn` |
| 128 | `ammo` |
| 64 | `weapon`, `gump`, `site` |
| 32 | `shape` |
| 16 | `frame` |
| 8 | `target`, `armour` as a shape, `dir` |
| 4 | `wclass`, `surface`, `armour` as a name |
| 2 | `sfx` |
| 1 | `event` other than `any` |

When two rules have the same weight, the one later in the file wins. A mod can therefore append an override. The engine asks once per sound. There is no chaining, except that `hit_layer` is asked after `hit` and plays in addition.
## Volume categories
Every sound that goes through the sound map belongs to one of five categories, and the player sets one volume (0 to 100 percent, never above 100) for each. Music and speech keep their own volumes.
| Category | Default for |
|---|---|
| `combat` | `swing`, `hit`, `hit_layer`, `deflect`, and the `deflect_actor` and `deflect_object` sites. |
| `interface` | `gump_open`, `gump_close`, `page_turn`, and the `gump_button`, `pickup_refused`, `drop_refused`, `drop_gump`, `drop_map` and `ready_drop` sites. |
| `ambience` | `egg`, and `engine` sounds that name no site (ambient sounds, weather). |
| `world` | `usecode`, `usecode_item`, `script`, `shape_sfx`, `usecode_call`, and the `schedule` and `guard_hammer` sites. |
| `magic` | Explosions, thunder and the fire field spell, which the engine puts in `magic` itself. Sounds a spell plays from usecode are `world` unless a rule says `category=magic`. |
A rule can move a sound to another category with `category=<name>` after the target, for example `rule event=usecode sfx=12 -> 1800 category=magic`. A rule with an unknown category name is reported with its line and dropped, and the rest of the file loads.
The volumes are the keys `config/audio/categories/<name>` in `exult.cfg` (percent, default 100). The tables (the names, the default of each event and site, the 0 to 100 range) are in `audio/sound_categories.cc`.
The final volume of a sound is worked out in this order: the volume the engine chose, the rule's `volume=` percent, the category percent, then `sfx_volume`. A category at 100 changes nothing, so with all categories at 100 every sound plays exactly as before. A category at 0 plays nothing. With `EXULT_SFX_TRACE=2` each `SFX-MAP` line also ends with `cat=<name> catpct=<percent>`.
Sound calls that do not go through the sound map (speech, music, and a few direct calls) are not in a category.
## usecode_call
`event=usecode_call` fires when the engine enters a usecode function, so a sound can be attached to a function that plays none. It needs `fn=`. `shape` and `frame` are those of the object the function was called for (the `itemref`), for example the bucket. The rule's target plays once for each entry into the function. A function a mod overrides and then calls with `.original` counts once, not twice.
```
# Using a bucket on a well. Retail fn 0x889 runs once per use, when the bucket is filled.
rule event=usecode_call fn=0x889 shape=810 -> 30
```
With no `usecode_call` rule loaded the cost is one boolean test for each function entry. To find which function runs at the moment you want, add a `usecode_call` rule for any function and run with `EXULT_SFX_TRACE=1`: every function entry then prints a `SFX-MAP event=usecode_call` line with its number and the caller's shape.
## usecode_click
`event=usecode_click` fires when a usecode function calls `click_on_item` and gets an object back, that is, when the player has chosen a target (or a script has set one). It needs `fn=`, the function that asked. `shape` and `frame` are those of the `itemref` (the bucket), and `target` (or `surface`) is the shape of the object chosen. A click on bare ground (no object) does not fire it. Use it when the sound belongs to the moment of choosing, which `usecode_call` cannot know because it fires on entry to the function, before the click.
```
# A bucket used on a well: retail fn 0x889 asks for the target first, then fills the bucket.
define surface wells 471 617 958
rule event=usecode_click fn=0x889 surface=wells -> 30
```
With no `usecode_click` rule loaded the cost is one boolean test for each `click_on_item`. `EXULT_SFX_TRACE=1` prints a `SFX-MAP event=usecode_click` line with `fn`, the caller's `shape` and the `target` for every click, once any `usecode_click` rule is loaded.
## item_say
`event=item_say` fires when a text bubble is shown over an object, whether usecode called `item_say` or a script used the `say` opcode. `shape` and `frame` are those of the object the bubble is over. `fn` is the usecode function that is running, or -1 when a script shows the bubble. The sound is heard from the object (louder near the avatar). In the Exult categories it is `ambience`. It lets a bark or a meow, which retail shows only as text, make a noise without changing any usecode.
```
# Dogs (shape 496) and cats (shape 495) in Serpent Isle show @Bark!@ and @Meow!@ with no sound.
rule event=item_say shape=496 -> 2440,2441,2442 gap=6
rule event=item_say shape=495 -> 2443,2444 gap=10
```
A rule keyed on the shape matches every bubble over that shape, so use `gap=` when the bubbles are frequent. With no `item_say` rule loaded the cost is one boolean test for each bubble.
## Examples
```
# sound_map.txt
version 1
name My Mod Sounds
game si

define wclass polearm 592 603
define armour plate 573 576 419
define surface flesh 478 691 725

# A class of weapons shares a swing sound, one weapon has its own.
rule event=swing wclass=polearm -> 3004
rule event=swing weapon=592 -> 1130

# The same weapon with a certain ammunition.
rule event=hit weapon=597 ammo=722 -> 1330

# An armour sound on top of the hit.
rule event=hit_layer armour=plate -> 1500 volume=60

# Usecode function 0x3D0 plays 12, which is also used elsewhere.
rule event=usecode fn=0x3D0 sfx=12 -> 1800

# Silence one call.
rule event=usecode fn=0x1D0C sfx=42 -> none

# A sound egg, by position.
rule event=egg tx=733 ty=1215 -> 1700

# Windows and pages.
rule event=gump_open gump=spellbook -> 1010
rule event=page_turn gump=spellbook dir=next -> 1012
rule event=page_turn gump=spellbook dir=prev -> 1013
```
## Black Gate and Serpent Isle
The file is looked up as `<PATCH>/sound_map.txt` in whichever game is running, so a Black Gate mod and a Serpent Isle mod each ship their own. The two games number their sounds differently, so write numbers for the game the file belongs to and add `game bg` or `game si` when the same patch folder could be used by both. Function numbers (`fn`), shapes and gump shapes are also per game. The event kinds and keys are the same in both. A rule that names a gump, shape or function the running game does not have simply never matches.

## Choosing original or mod sounds
The setting `config/audio/effects/mod_sounds` in `exult.cfg` selects:
* `yes` (the default, also used when the key is missing): the mod's loose files and `sound_map.txt` are used.
* `no`: both are ignored and the stock sound pack plays exactly as without the mod.

The key is global, not per game. The themed Options window shows it as a row on its audio tab when a mod provides sound effects.
## Loading and error handling
The map is read when the game starts and again when the audio settings are applied. A bad line is reported once on standard error as `SOUNDMAP: sound_map.txt:<line>: <reason>` and skipped. It is never fatal. A file with `game bg` is ignored in Serpent Isle, and the reverse.
## Debugging
Set the environment variable `EXULT_SFX_TRACE=1` (`2` adds the category). Exult then prints one `SFX-MAP` line to standard error for every sound the engine asks about (event, number, function, shape, the number it became, and the line of the winning rule) and one `SFX-PLAY` line for every sample it plays (`loose=1` means a loose file was used).
## Compatibility notes
* Scripts restored from a save game lose the usecode function that created them. `fn` does not match them (their `fn` is -1). Key such sounds by `shape` or `sfx` instead.
* Sounds played through the Audio code by number only, such as speech and music, are not affected.
* The classic `AudioOptions_gump` is not changed.
