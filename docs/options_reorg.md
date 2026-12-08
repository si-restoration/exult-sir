# Options and Cheats reorganisation, performance presets, per-window style

Branch `feature/options-reorg`. Card: `.agents/tasks/pm/cards/options-reorg.md`. Registry block: `docs/sir/registry.md` section 22.
Enhanced and Modern only. Classic keeps stock's own Options gumps and the stock cheat screen; with no new key set, nothing else changes.

## What it does

1. **One settings manifest.** `gumps/Mui_settings_manifest.cc` holds a table with one row per setting: its ref (`<tab>/<row id>`), its tree group, a cost class (free, cpu, gpu, memory) and the value each preset gives it. The Options tree (`Mui_options_model::tree()`) is generated from it, so is the preset logic. A new effect adds one row to the table.
2. **Regrouped Options.** Eight sections, in this order: Game, Display, Look and feel, Graphics and effects, Sound, Text and speech, Controls, Advanced. Every one of the 152 old rows has a place, listed with its old place in `.agents/tasks/options-reorg/grouping.md`. Stored config keys, row ids and the classic gumps behind them did not change, and an old `exult.cfg` loads as before. The old tab names (`open options video`) still open their place.
3. **Regrouped Cheats.** The sidebar groups are Party, NPCs, Items, World and Debug (were Party & travel, World, Scripts & flags, Troubleshooting). Section keys are unchanged.
4. **Performance presets.** Graphics and effects > Performance preset. Low, Medium, High, Ultra, and Custom. Choosing a preset sets the preset rows (below) in one step; they stay individually changeable. The row shows the preset the rows add up to, or Custom. The choice is written (`config/video/perf_preset`) only when applied, so a config that never used it is unchanged. Rows no preset touches (language, sound, controls, style, shortcut bar) are never changed by one.
5. **Machine suggestion ("auto").** `config/video/perf_suggest` (default yes). When Exult starts on a machine it has not seen (renderer accelerated or not, core count, window size rounded to 64 px) the Options window shows a one-line suggestion as its help line. It never changes a setting. The machine is stored in `config/video/perf_preset_machine`, so it shows once per machine. First run counts as a new machine. It appears when the Options window opens, not at game start.
6. **Per-window style.** Look and feel > Style has a row for each of: Options window, Cheat window, Game menu, Journey Log, Quest Journal, Books and scrolls, World map, Inventory and paperdoll, Shortcut bar, Conversations. Each is Follow the menu style (default), Classic, Enhanced or Modern. The key is `config/gameplay/window_style/<window>` (Conversations keeps its older `config/gameplay/dialogue_style`). `Mui::window_style(window)` reads it, `Mui::themed(window)` uses it. With the menu style Classic, a window set to Enhanced or Modern is themed and the rest stay stock. With the menu style Modern, a window set to Classic opens the stock screen.

## Preset values

| Row | Low | Medium | High | Ultra | Cost |
|---|---|---|---|---|---|
| Shaded light | no | yes | yes | yes | cpu |
| Shadows | no | no | yes | yes | cpu |
| Colour | no | yes | yes | yes | cpu |
| Sun | no | no | yes | yes | cpu |
| Weather light | no | no | yes | yes | cpu |
| Cloud shadows | 0 | 0 | 40 | 70 | cpu |
| Lightning shadows | no | no | yes | yes | cpu |
| Precipitation | no | yes | yes | yes | cpu |
| Rain and snow size | Classic | Classic | Larger | Large | cpu |
| Splashes | no | no | no | yes | cpu |
| Smooth zoom | no | no | yes | yes | cpu |

Only rows that are config switches or counts take part (they have no classic gump). The suggestion: 2 cores or fewer, Low; software rendering, Medium (High with 6 or more cores); accelerated, Medium below 4 cores, High from 4, Ultra from 8. "Ultra uses the GPU paths where present": this branch has no GPU option row yet; a GPU feature adds a manifest row with an Ultra value.

## Data and keys

New keys (all in `data/mui_config_keys.txt`): `config/video/perf_preset`, `config/video/perf_suggest`, `config/video/perf_preset_machine`, `config/gameplay/window_style/*`. No data file. No usecode, key action or save-file change. Strings 0x1270-0x1297.

## Tests (headless, `tools/mui/tests`)

- `options-manifest.mui` (selftest `expect-manifest`): every row has one entry in an existing group, preset values are choices of their rows, each preset matches itself, presets only turn effects on as they go up, the suggestion and signature follow the machine.
- `options-presets.mui` (`expect-presets`, plus the window): choosing a preset sets its rows, one changed switch shows Custom, nothing is written before apply, the key is absent on a stock config.
- `window-style.mui`: no key means every window follows; each override; the old Enhanced name; windows open in their own style in every combination of menu style; the rows write the key at once.
- Updated: `options-coverage` (163 rows, 164 with a mod that has sound effects), `options-tree`, `options-search`, `options-roundtrip` (timeout raised: 12 more rows), `options-live`, `focus` (the new groups are walked at three sizes in both styles), `controller-win-options`, `cheats-tree` and the scripts that open a group by id.

## Timings (UI budget, rule 9)

Options window, `tools/mui/tests/frame/options.mui` with `EXULT_UI_FRAME_TIMING=1`, plain test scene (no shaded light), headless, load average about 5 (not under the bench lock: the kit's scene would not compile against the current mod). One run per cell.

| Size | Style | Frame p50 / p95 ms | UI paint p50 / p95 ms | Open ms | Repaints while held |
|---|---|---|---|---|---|
| 960x600 | Enhanced | 2.9 / 3.6 | 0.12 / 0.18 | 4.1 | 0 |
| 960x600 | Modern | 3.0 / 3.6 | 0.12 / 0.24 | 4.1 | 0 |
| 1146x480 | Enhanced | 2.7 / 3.3 | 0.10 / 0.16 | 5.5 | 0 |
| 1146x480 | Modern | 3.2 / 3.5 | 0.11 / 0.13 | 2.9 | 0 |
| 1280x800 | Enhanced | 5.3 / 6.3 | 0.18 / 0.22 | 7.1 | 0 |
| 1280x800 | Modern | 5.5 / 6.2 | 0.16 / 0.20 | 6.5 | 0 |

All inside the budget (frame p50 16/14/20 ms, UI paint 1 ms, first paint 40 ms, zero repaints held). To be measured again at integration on a quiet machine with the bench kit.

## Known limits and next

- The suggestion shows when Options opens, not at game start.
- Presets cover the effects that exist as config rows today. Effects that are classic-gump rows (smooth walking, smooth scrolling) are not in a preset.
- The Conversations row reuses `dialogue_style`, whose values are the same four.
- The mod's own themes appear in the menu style list but not in the per-window rows (a stored mod theme name still works).
- Next: a manifest row for each phase 2 graphics switch; a GPU row for Ultra.
