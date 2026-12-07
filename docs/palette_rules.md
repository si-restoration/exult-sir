# Palette rules (`palette_rules.txt`)

A mod can change the palette the game clock loads, and when it loads it, with one text file. No eggs are needed. It generalises what the clock already does when a storm swaps in the darker overcast palette.

This page is the reference and the design doc. It follows the layout of the shaded light document (`docs/shaded_light.md` on `feature/shaded-light-clean`): the format, then how it works, the design choices, the config keys, timings, known problems and what's next. Code: [palette_rules.h](../palette_rules.h) and [palette_rules.cc](../palette_rules.cc) (parser and resolver, 380 lines), `Game_clock` in [gameclk.cc](../gameclk.cc), `Palette::load_index` in [palette.cc](../palette.cc). Test: [palette_rules_test.cc](../palette_rules_test.cc) in `make check`. Card: `.agents/tasks/pm/cards/mod-palettes.md` (local). Integrated in batch 8.

With no `palette_rules.txt` the game behaves exactly as stock Exult: no rule is read, no extra state is kept and the clock runs its old code path.

## What a rule does

The clock picks a palette *slot* as before: day, dawn or dusk, night, overcast or fog. Light spells, candles, infravision and invisibility still win, because they pick their own palettes (6, 7, 11, 12, 3). A rule only replaces the palette *behind* a slot. It does not change when storms start or when lights count as lit.

| Slot name | Palette number it stands for |
|---|---|
| `day` | 0 |
| `dawn`, `dusk` | 1 (the engine uses one palette for both; use `hours=` to tell them apart) |
| `night` | 2 |
| `overcast` | 4 |
| `fog` | 5 |
| `*` | each of the slots above |

## File format

The file is `<PATCH>/palette_rules.txt`. `#` starts a comment. Each line is one rule, written as `key=value` fields separated by spaces. Rules are read top to bottom and the **last matching rule wins**. A bad line is skipped and reported on the console; it does not stop the other lines.

| Field | Meaning |
|---|---|
| `slot` | Which slot to replace (names above). Required. |
| `palette` | Required. A `palettes.flx` index 0-255, or `mix:A:B:pct`, a blend of palettes A and B with `pct` percent of B (0-100). `mix` needs no palette art: `mix:0:2:50` is a day halfway to night. 0 and 100 are the plain palettes A and B. Indices above 12 come from the mod's own `<PATCH>/palettes.flx`. |
| `hours` | `from-to`, 0-23, inclusive, wrapping past midnight (`22-3`). The hour is the one the palette is shown in. |
| `map` | Map number. |
| `region` | `x0,y0,x1,y1`, a rectangle in tiles around the Avatar, inclusive. |
| `flag` | A global flag number that must be set. `!n` means it must be clear. Decimal or `0x` hex. |
| `mood` | The usecode mood number (below) that must be current. |
| `weather` | `clear`, `overcast`, `fog` or `any` (the default). It is the clock's weather, the same cloud and fog counts that pick the overcast and fog slots. |
| `fade` | Game minutes to cross-fade when a rule starts or stops because of a flag, a region, or a mood change. Default 0: switch at once. A change at an hour boundary uses the clock's own hour-long fade, as in stock Exult. |
| `dim` | A percentage, 0-100. Read and ignored by stock Exult. Reserved for mods or builds with local dimming. |

Fields that are left out match everything.

### Examples

```
# The whole day is gloomy: a 60% blend of day and night.
slot=day       palette=mix:0:2:60
# A storm would otherwise be brighter than that gloomy day, so give it its own row.
slot=overcast  palette=mix:4:2:60
# Palette 16 from the mod's palettes.flx, only in the afternoon, only on map 0.
slot=day       palette=16 hours=12-17 map=0
# A region (tile rectangle) with a heavy dusk at midday, fading over 5 minutes.
slot=day       palette=mix:0:1:70 map=0 region=1100,2000,1400,2300 fade=5
# After a story flag the day turns to mood 3 (set by usecode).
slot=day       palette=18 flag=0x2A1 mood=3 fade=10
```

A rule for `day` does not touch a storm. The slot is `overcast` while it rains, so write an `overcast` row as well if the storm should be dark. This is deliberate: stock overcast is brighter than a dark mod day, and the author knows best how dark a storm should be.

## Usecode: `UI_set_palette_mood`

```
void UI_set_palette_mood(int mood, int fade_minutes)
```

Sets the current mood, 0 to 255; 0 clears it. Rules with `mood=N` match while the mood is N. `fade_minutes` replaces the matching rule's `fade` for this change, and 0 means "use the rule's own". The call does nothing visible if no rule uses the mood. The number is BG 0xEC and SI 0xED in this build; it may change when upstream assigns one. The mood is saved in `gamewin.dat` (one extra byte, only while a mood is set, so a game without a mood writes the same file as stock Exult).

## When rules are looked at

Rules are evaluated when the clock sets its palette (hour changes, weather, light changes, loading a game, a mood change) and **once per game minute** for changes of flag or place. A flag set by usecode, or the Avatar crossing into a `region`, takes effect within about one game minute. There is no per-frame work.

A change that starts while an hour-long clock fade is under way takes effect when that fade ends. A change that starts during another rule fade starts the new fade from the palette on screen.

## Configuration

| Key | Default | Meaning |
|---|---|---|
| `config/video/palette_rules/enabled` | `yes` | `no` ignores the file. |
| `config/video/palette_rules/dim/max` | `100` | The player's limit, in percent, on how much darker than the stock palette a rule may make the screen (brightness lost, measured on the palette). 100 is no limit, 0 turns the rules' darkening off. A palette that is too dark is blended back towards the stock palette of its slot just far enough; a `mix` that is too dark falls back to its brighter end first. |

Both keys are `exult.cfg` only. The stock Options gump has no layout for a new row without reworking it, so there is no gump row here.

## How it fits the engine

* `palette_rules.h` and `palette_rules.cc` hold the parser and a pure `resolve(context, slot)`; they know nothing about SDL or the game. They are unit tested with `make check`.
* `Game_clock::set_time_palette` asks the rules for the palette of the old and new slot, and then does what it always did with the two numbers. Weather changes, hourly fades and light changes are unchanged.
* A `mix` is carried through the existing `Palette::set` and `Palette_transition` calls as a single packed integer, and built in `Palette::load_index`.
* Mod palettes (index 13 and up, and blends) keep the border colour in entry 255, like palettes 0-12.
* The UI layer's fixed palette is still chosen by the palette *number*; a rule palette counts as "not the day palette".

## Limits

* The clock has one dawn/dusk palette, so `dawn` and `dusk` are the same slot.
* `weather` is the clock's overcast and fog state. It does not tell rain from snow.
* The darkness limit is measured on the palette's brightness, not on what is on screen.

## Design choices

**One text file, no eggs.** The Exult Ultima 8 mod team asked for a darker daytime: "It isn't really doable without tons of eggs though." Rules keyed on hour, place, flag, mood and weather cover that without placing anything.
**Generalise the storm swap.** The clock already replaces the day palette with the overcast one in a storm. A rule replaces the palette behind a slot the same way, so the existing fades, light spells, candles, infravision and invisibility keep working and keep winning.
**Last matching rule wins.** Rules read top to bottom. A mod writes a general row first and its exceptions after. A bad line is reported and skipped, and does not stop the others.
**`mix:A:B:pct` needs no palette art.** A modder can try `mix:0:2:50` (a day halfway to night) without drawing a palette. It travels through `Palette::set` and `Palette_transition` as one packed integer (flag bit 24, A, B, percent), so there is no new transition code. `Palette::load_index` builds it and `Palette::has_border` gives palettes above 12 the border colour in entry 255.
**Evaluate on events and once a game minute.** Rules are evaluated when the clock sets its palette, and once per game minute for a changed flag or place (`Game_clock::check_palette_rules`, next to `Check_freezing`). A mood change is applied at once. There is no per-frame work. The worst delay for a flag or region is one game minute (about 6 seconds at normal time rate).
**Storms are the author's call.** A `slot=day` rule does not darken a storm. The author writes an `overcast` row. A stock storm is brighter than a gloomy mod day, and the author knows how dark it should be (James, 2 Dec).
**A mood is a usecode number.** `UI_set_palette_mood` lets story scripts switch rule sets. The mood is saved as one byte at the end of `gamewin.dat`, and only while a mood is set, so a game without a mood writes the stock file.
**The player has a cap.** `dim/max` limits how much darker than stock a rule may make the screen. A palette that is too dark is blended back towards the stock palette of its slot, just far enough. A `mix` that is too dark falls back to its brighter end first. The cap is measured on palette brightness (luminance, cached per game).
**`dim=` is reserved.** Stock Exult parses and ignores it. A build with local dimming can read the same file.
**Off means off.** With no file, an empty file, comments only, or `enabled=no`, `palette_rules.empty()` short-circuits `apply_palette_rules`, `check_palette_rules` and `set_mood`. The clock runs its old path.
**Pure parser.** `palette_rules.{h,cc}` know nothing about SDL or the game (rule 12), so the resolver can be tested alone.

## Data formats and config keys

| What | Where |
|---|---|
| Rules | `<PATCH>/palette_rules.txt` (format above) |
| Mood | `UI_set_palette_mood(mood, fade_minutes)`: Black Gate 0xEC, Serpent Isle 0xED, SI beta 0xEC. The numbers are provisional (below) |
| Save | one byte at the end of `gamewin.dat`, only while a mood is set |
| Config | `config/video/palette_rules/enabled` (`yes`), `config/video/palette_rules/dim/max` (`100`) |
| Palettes | `palettes.flx` index 0-255. Indices above 12 come from the mod's `<PATCH>/palettes.flx` |
No exultmsg ids, key actions or flx entries. The two config keys are in `exult.cfg` only.

## Timings against the budget

There is no new draw code, so the render budget (rule 9) is checked for "no regression" rather than for a new cost. Palette work happens on the clock's own events: an hour change, a weather change, a light change, a load, a mood change, and one evaluation per game minute. An evaluation walks the rule list once. With no file, the clock skips it.
Batch 8's render A/B against batch 7 (8 cells, two alternating runs, bench lock held, load 5 to 9, not a quiet machine) found median deltas of p50 -10.4 to +1.2 ms and p95 -4.5 to +2.9 ms. The palette-fade scene was run 5 times because the clock's palette work is what it exercises: p95 median 22.3 ms against 21.1 ms, p50 6.0 against 6.4 ms, inside the 25 ms limit. One run on the new build read 29.7 ms and was judged an outlier.
Checks:
- `palette_rules_test` (`make check`): parser and resolver.
- The scratch harness `scenarios.py` (kept in the mod repo's `.agents/tasks/mod-palettes/`, not committed to the engine): 88 checks, 0 failed. With no file, an empty file, comments only, or `enabled=no`, palette dumps are byte-identical to the base build at every hour (Black Gate hours 0-23 at :00 and :59, 56 dumps; Serpent Isle 22 dumps), around fades, in a storm and in fog, and `gamewin.dat` is identical. Rules (always, mix, hours, flag, region, mood), the intrinsic, a saved and reloaded mood, a rule fade, `dim/max`, storm rows and the existing fade all pass.
- `usecode/tests/test_intrinsic_args.py`: passes.
- Batch 8 (Edition): the same scenarios pass on the integrated build, and the Edition's shaded light still gets its `shaded_world` flag and the from and to palettes.
`Mui` tests and `run-headless.sh 0x1E01` do not apply to the upstream base (no Mui).

## Known problems and limits

- The clock has one dawn/dusk palette, so `dawn` and `dusk` are the same slot.
- `weather` is the clock's overcast and fog state. It does not tell rain from snow.
- The darkness limit is measured on the palette's brightness, not on what is on screen.
- A change from a flag, region or mood during an hour-long clock fade takes effect when that fade ends.
- Rules for flags and regions react within one game minute, not at once.
- **Lamps on a dark day.** A rule palette changes the colours, not the clock's idea of day. A dark mod day does not light torches by itself. theGreyWanderer raised this in Discussion #1102: weather and mood should blend into the resolved ambient light, not swap whole palettes.
- **Natural light (PR #1017).** `Palette::palette` can now hold a rule's index or a packed mix. A test of the form `palnum != PALETTE_DAY` in a rebased #1017 would see the rule's choice, so a rule that loads palette 2 in the day looks like night to it. Settle this when rebasing: either the clock exposes the slot, or #1017 reads the slot.
- **The intrinsic number is provisional.** Upstream's next free numbers are BG 0xE5 and SI 0xE6, which the SIR registry reserves for the list widget. The upstream PR takes whatever the maintainers assign. `bgintrinsics.h`, `sibetaintrinsics.h`, `siintrinsics.h` and the registry row change together.
- `docs/exult_intrinsics.md` is generated by the website backend, so the intrinsic is documented here only.
- Options: `dim/max` is `exult.cfg` only. James decided on 2 Dec that the cap should be visible in Options. The stock Options gump has no group for a new row, and a row needs exultmsg ids, which this part avoids. The Edition has no row yet either.
- No mod ships a `palette_rules.txt` yet. The Serpent Isle Restored mod has none.
- `clang-tidy` (batch 8): style warnings in `palette_rules.cc`. Nothing from bugprone or the analyzer.
- Style left as is: stray blank lines in `gameclk.cc`, mixed `#include` indentation in `gameclk.h`.
- Fixed after review: a save with a mood no longer cross-fades from a stale choice on load (`Game_clock::restore_mood`), and the luminance cache is reset per game (`f69b0c923`).
- The choices on the card are still "assumed, James to confirm" (intrinsic number, cap meaning, key names).

## Upstream status

The format was posted for feedback as Discussion #1102. DominusExult was not sure about the idea and said modders should agree. theGreyWanderer preferred blending into the resolved ambient light. James decided on 2 Dec to hold the upstream pull request, keep this part in the Edition for now, agree with the blending approach, and offer to fit whatever the modders settle on. The format keeps `mix`, so a blended mood can be written as a rule today.

## What's next

These are possibilities. None is scheduled.

- Part B: local dimming in the Edition's shaded light (`dim=` as an ambient and sky scalar). It waits on the cloud pass's ambient-only relight, which is now integrated.
- Blend, don't swap: a mood that scales the resolved ambient light instead of replacing the palette, if the modders settle on that.
- An Options row for `dim/max` in the Edition.
- Outdoor lamps that switch on once the sky is dim enough (James's decision 4 on the card).
- The upstream pull request, once the modders agree on a format.

## Credits

- **The Exult team.** The clock's palette slots, `Palette`, `Palette_transition` and the storm swap are theirs. This feature generalises them.
- **The Exult Ultima 8 mod team.** They asked for darker days without eggs.
- **theGreyWanderer and DominusExult.** Their feedback on Discussion #1102 shaped the next steps.
