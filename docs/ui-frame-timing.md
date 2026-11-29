# UI frame timing (headless bench)
A frame counter for windows, menus and dialogues, so a UI feature can be measured against rule 9 of the engineering policy. It sits next to the existing `EXULT_FRAME_TIMING` timer, which only covers the main loop with no window open.
Environment variables (bench only, none is a config key):
| Variable | Default | Meaning |
|---|---|---|
| `EXULT_UI_FRAME_TIMING` | off | Record every loop pass that runs while a window, menu or dialogue is open, and print the `UI-*` lines below (when a script calls `ui-end`, and for anything left at exit). Unset: every hook is one test of a constant bool and nothing is printed. |
| `EXULT_UI_FRAME_TIMING_RAW` | off | With the above, append one line per recorded pass to this file: label, phase, total us, UI us, world us, show us, kind (1 repaint, 2 blit only, 0 idle, +4 if a frame was presented). |
## What is measured
A pass is one turn of a loop that can show UI: the main loop (non-modal gumps such as the container list), the modal gump loop (Options, Quest Journal, the party Inventory, Yes/No) and the themed dialogue's wait loop. A pass is recorded only while a window is open. The first paint of a modal window (before its loop starts) is a pass of its own. The first paint of a dialogue is not captured: it happens before the wait loop.
| Part | What it times |
|---|---|
| UI paint | `Gump_manager::paint` (every gump layer, including a themed window's rebuild), the modal backdrop paint, the dialogue panel's paint. |
| World paint | `Game_window::paint(rect)` minus the UI paint inside it: map, objects, effects, shaded light. |
| Show | `Game_window::show`: composite the layers and present. |
A pass is a **repaint** when the world or a UI layer was painted in it. A **blit only** pass presented a frame without painting (cursor, palette). A pass with neither is **idle**. A UI rebuild is `Mui_window::paint` doing work (its dirty flag was set).
## Output
Same fields as `SHOWN-TIMING`. `label` and `phase` come from the script.
```
UI-FRAMES label=modern/960x600/options phase=act: frames=66 repaints=13 ui_repaints=13 world_repaints=13 ui_rebuilds=13 shown=13 blit_only=0 idle=53
UI-REPAINT label=... phase=act: n=13 mean_us=.. p50_us=.. p95_us=.. p99_us=.. max_us=..     whole pass, repaint passes
UI-PAINT   ...                                                                             UI paint, passes where the UI painted
UI-WORLD   ...                                                                             world paint, passes where the world painted
UI-SHOW    ...                                                                             show, repaint passes that presented a frame
UI-IDLE    ...                                                                             whole pass, idle passes
```
Percentiles are `v[p * (n - 1)]` of the sorted values, as in `Bench_print`.
## Script commands (`gumps/Mui_selftest.cc`, `ui_frame_timing.cc`)
| Command | Meaning |
|---|---|
| `ui-label NAME` | Start recording under this label; the phase goes back to `act`. |
| `ui-phase NAME` | Phase for the passes that follow. The kit uses `open`, `hold`, `act`. |
| `ui-hold N` | Run N more passes of the script driver, then go on. Counts frames, not time, and works with the counter off. Silent while it holds, so no echo line is timed. |
| `ui-end` | Print the label's lines and forget them. |
| `inv-gump wheel-classic SPEC DY` | A mouse wheel turn over a classic gump (the container list view), for scrolling it. It first moves the pointer onto the gump: a non-modal gump takes the wheel by the pointer position, otherwise it falls through to the cheat world scroll. |
| `inv-gump expect-pointer-over SPEC` | Checks the game pointer is over the classic gump, so the wheel reaches the gump and not the world scroll. |
The scripts are `tools/mui/tests/frame/{options,quest-journal,inventory,container-list,dialogue,toolsbar}.mui` (toolsbar holds the HUD strip: items given and taken, focus moved). They need `STYLE` (`ultima` is Classic: Enhanced, or `modern`), `W`, `H`, `UI_HOLD` and `UI_STEPS` in the environment. Each opens its window (phase `open`), holds it (`hold`), then presses keys or turns the wheel for `UI_STEPS` passes each (`act`), and holds again.
## Running it
The bench kit does the settings (`.agents/tasks/hygiene/perf2/`): `go-ui.sh TAG EXE WINDOW STYLE W H [HOLD] [STEPS] [LIGHT]` runs one cell, `ui-budget.sh EXE OUT PREFIX` runs windows x 960x600, 1146x480, 1280x800 x both styles, and `ui-budget-table.py OUT` prints the tables. The scene is Fawn at night, still (the standard night-still scene), with shaded light on at James's settings and fps 20. The kit does not use the new-game start position: an NPC with a Talk schedule can walk up there, and the script then runs inside that conversation and never quits. `_run.sh` clears `EXULT_SHADED_*` unless `BENCH_VERIFY` is set, and a run with `verify_paints > 0` is rejected. Measuring needs `.agents/tasks/bench.lock`, and no make, clang, ld or exult running.
## Reading the numbers
- Rule 9 asks that an open window does no world repaint while nothing changes: the `hold` rows must show `repaints=0`.
- The `act` rows are the per-frame cost of a UI repaint. A themed modal window pauses the game, so its world paint is the paint of a still scene. A non-modal gump (the container list) runs in the main loop, so its idle passes include game logic and its repaints include the world's animation.
- The budget in the tables is the render budget of rule 9 as a reference. 1280x800 is not in that budget; its row uses the 1720x720 limits. A UI feature is also compared with the same script on the base build (+5% p50, +10% p95).
- Each recorded pass includes the script driver's own work (one key press or wheel event per command, an echo line for each command except a holding `ui-hold`).
