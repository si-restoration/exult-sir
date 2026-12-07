# Live windows: keep playing with windows open
How the option "Pause while windows are open" works, why it works that way, and what it costs.
It is on by default, which is stock Exult's behaviour. Turned off, the Quest Journal (and the Inventory, container lists and paperdolls, which already behaved this way) stays open as a panel over the running game.
The code is in [gumps/Mui_window.cc](../gumps/Mui_window.cc) (`set_live`, `live_event`, the live-mode branches), [gumps/Mui_router.cc](../gumps/Mui_router.cc) (`open_quest_journal`), [gumps/Gump_manager.cc](../gumps/Gump_manager.cc) (`update_gumps`) and `Handle_event` in [exult.cc](../exult.cc).
Related notes:
- [quest_journal.md](quest_journal.md): the window that goes live.
- [shortcut_bar.md](shortcut_bar.md): the bar stays usable over a live window.
- `modern_paperdolls.md` (branch `feature/paperdolls`): the themed paperdoll is non-modal for the same reason.
Card: `.agents/tasks/pm/cards/live-windows.md` (local).
## 1. What it is, and how to turn it on
Stock Exult already has an option for this, "Gumps pause game" (`config/gameplay/gumps_dont_pause_game`). The Inventory, the container gumps and the paperdoll are non-modal gumps. The game manager stops the time queue for them only while the option is on.
The themed Quest Journal was different. It ran its own modal loop, so it stopped the world whatever the option said. James asked on 29 Nov: "Would it ever be possible to have things like the journal and inventory open but you can continue gameplay?"
In the Edition's themed Options, the row is called **Pause while windows are open** (Options, Game engine). In Classic Options it keeps its stock name.
- **On** (default): opening one of these windows holds the world still.
- **Off**: the windows stay open as panels over the running game. Time and weather move, NPCs keep to their schedules, the party keeps walking, and you can walk the Avatar with the mouse beside a window.
Options, Save / Load, Cheats, the game menu, the world map and every dialog stay modal whatever the option says.
## 2. How it works
With the option off, `Mui::open_quest_journal()` creates the journal on the heap, calls `Mui_window::set_live(true)` and adds it to the gump chain with `Gump_manager::add_gump`. The gump manager's pause bookkeeping then applies, exactly as for the Inventory. A second press of the Journal key closes it.
A live `Mui_window`:
- is not modal (`is_modal()` is false) and draws no scrim, so the world is not dimmed;
- claims no game-coordinate point in `has_point()`. Instead `Handle_event` (exult.cc) first offers mouse, wheel and text events to the live windows (`Mui_window::live_event`). A press on the frame or on an open popup goes to the window, and the window keeps the moves and the release that follow. Everything else goes to the game;
- takes Escape, Tab, Enter and Space, every key while a text field or key capture has the focus, and every key while a popup is open (`handle_kbd_event`). Other keys (walking, hot keys) reach the key bindings;
- is stepped once per main-loop frame by `Gump_manager::update_gumps()` and `update_gump()`, which run the same per-frame `run()` that the modal loop calls (pending actions, hover, tooltips, caret, the test driver). When the window is done it removes and deletes itself there, outside any widget callback;
- is deleted by `close_all_gumps()` like any non-persistent gump (for example when usecode closes every gump, or the Avatar dies).
With the option on, or in the Classic style (no themed journal), the old modal path runs and nothing changes.
Wiring: the live path is taken only when `gumps_dont_pause_game()` is true and the style is themed. Every live change inside `Mui_window` is gated on `live_mode`, and `Handle_event` walks an empty list when no live window exists.
## 3. Design choices
**Reuse the stock option.** No new config key. A second switch would let the two disagree, and the Inventory's behaviour already follows the stock key. The themed Options row is only relabelled (exultmsg 0x11C0, help 0x11C1), because "Gumps pause game" reads as a developer's name.
**Join the gump chain.** The alternative was to make `do_modal_gump` advance the world itself. That would have copied the main loop and its pause rules and still kept input exclusive. Joining the chain reuses the stock option and the stock bookkeeping, so the journal behaves like the Inventory. The cost is a second event path (`live_event`) with its own focus rules, which is the part with the most tests.
**Only the journal changes.** The code audit found that the Inventory, container list views and paperdolls were already non-modal. Making the journal live is the whole engine change.
**The window keeps the mouse press and its release.** A drag that starts on the frame must not leak into the game when the pointer leaves the frame. After the first press, the window owns the moves and the release.
**Default stays Pause.** Today's behaviour is unchanged for anyone who does not touch the option.
**Settled by James, 2 Dec (assumed until he confirms):** the option decides in combat (no auto-pause); no see-through or auto-fade while walking (the existing Menu opacity applies); the controller takes a live window as it takes the Inventory (`Gump_manager::pad_gump`), with no new focus-switch binding.
## 4. Data formats and config keys
- Config: `config/gameplay/gumps_dont_pause_game` (stock, `yes` means do not pause). Default `no`.
- exultmsg: 0x11C0 "Pause while windows are open", 0x11C1 its help (block `live-windows`, 0x11C0-0x11CF, `docs/sir/registry.md` section 17).
- No data files, key actions, intrinsics, save files or `flx.in` entries.
## 5. Tests
- `tools/mui/tests/live-windows.mui` (24 checks, run by `tools/mui/tests/run.sh`): the journal is modal and the clock and an NPC stand still with the option on. With it off, the Inventory and the journal are open while the clock advances, an NPC walks and a held right button beside the window walks the Avatar. Clicks on the frame go to the window, Tab and Escape reach the window, the Journal key toggles it, turning the option on brings back the stock pause, the themed Options row is found by its new label, and Classic opens no live window.
- `tools/mui/tests/live-windows-shortcutbar.mui` (33 checks, batch 7): with the option off, the floating shortcut bar docks, drags, snaps and moves by key over an open Inventory and Journal, and its buttons work with both open. This test found a real defect before release: after one bar move, a live Journal took the keyboard. The fix is in the shortcut bar (move mode takes the keyboard back).
- `tools/mui/tests/batch8-combined.mui` and `batch9-combined.mui`: the world map opens over a live Journal and Inventory, and they stay live after it closes.
- Stock-unchanged proof: `classic.mui` gump dumps from a base build (412cb4144) and this branch compare identical (`classic-compare.py`, 9 of 9). Doctor state dumps (`tools/test/run-headless.sh -D`, option off, Classic style) differ only in the git revision line.
- The script holds the world (`pause-world on`) between its timed checks, because Serpent Isle's opening runs a few seconds of world time into a new game, closes every gump and starts a scene.
- ASan and UBSan (batch 7): live-windows, the shortcut bar scripts and the combined check, zero reports. `leaks --atExit`: no new root.
## 6. Timings against the budgets
A live window paints into the same UI layers as before and repaints only when `run()` reports a change. There is no new render pass and no polling. Rule 9's UI budget applies. The numbers below come from batch 7 (UI frame counter, bench lock held, load 6 to 8 from other work, A/B against batch 6). They are for the windows with the option on (modal), which is the same paint path.
| Budget | Limit | Measured |
|---|---|---|
| Whole frame p50/p95 at 960x600 | 16 / 25 ms | journal 9.6-10.1 / 9.7-10.9, inventory 9.4-10.1 / 10.4-11.1, container list 5.8-6.0 / 6.2 |
| Whole frame p50/p95 at 1146x480 | 14 / 25 ms | journal 9.6-9.9 / 10.7-10.8, inventory 9.3-9.6 / 11.5-13.9, container list 6.6-7.0 / 7.2-7.3 |
| Whole frame p50/p95 at 1280x800 | 20 / 40 ms | journal 16.5-17.6 / 18.4-22.6, inventory 16.9-19.8 / 18.2-22.0, container list 9.2-9.8 / 10.5-11.2 |
| UI paint p50 / p95 | 1 / 2 ms | 0.1-0.4 / 0.1-0.8 ms |
| First paint | 40 ms | 11.4-35.5 ms |
| Repaints while held, nothing changing | 0 | 0 for every modal window |
Render A/B against batch 6 (five cells, two alternating runs): p50 5.7-8.4 ms against 5.8-7.5 ms, p95 15.6-34.5 ms against 17.3-37.2 ms. No regression, though the machine was not quiet.
What was not measured: a live journal held open over the running world. The world repaints every frame in that state, so "zero repaints while held" cannot hold, and the budget does not apply to it as written. The cost there is the world's own frame time plus the journal's paint on change.
## 7. Known problems and limits
- Combat does not pause by itself. The option alone decides, as for the stock gumps.
- No auto-fade while walking. The existing Menu opacity applies.
- The controller has no binding to switch focus between the game and a live window. A live window takes the pad as the Inventory does (`Gump_manager::pad_gump`).
- Usecode that closes every gump (an egg, a scene) closes a live journal as it closes the Inventory.
- Only the Quest Journal runs live. Options, Save / Load, Cheats, the game menu, the world map and dialogs stay modal by design.
- The world map and other full-screen windows cover live windows while they are open.
- No UI budget cell exists for a live window held over the moving world (section 6).
- `clang-format` reports violations in `gumps/Mui_options_model.cc`. The file already has 94 at base, and reflowing it would break the shared-file rule, so the one new row is left as written.
- `clang-tidy` (batch 7): `Mui_window.cc` has new style warnings (include-cleaner, implicit-bool). Nothing from bugprone or the analyzer.
- Two of James's assumed answers (combat, see-through) still need his confirmation.
## 8. What's next
These are possibilities. None is scheduled.
- James to confirm the assumed choices (combat, see-through, controller).
- A UI budget cell for a live window over the moving world.
- A controller binding to move focus between the game and a live window.
- New windows can call `set_live(true)` from the start. The world map is the obvious candidate (the minimap would stay open), and so are readable books.
## 9. Credits
- **The Exult team.** The option, the pause bookkeeping and the non-modal gump chain are stock Exult. This feature adds one window to that chain.
- **Layout.** This document follows the layout of the shaded light document (`docs/shaded_light.md` on `feature/shaded-light-clean`), as the studio model asks.
