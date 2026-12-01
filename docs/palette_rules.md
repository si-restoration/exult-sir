# Palette rules (`palette_rules.txt`)

A mod can change the palette the game clock loads, and when it loads it, with one text file. No eggs are needed. It generalises what the clock already does when a storm swaps in the darker overcast palette.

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
