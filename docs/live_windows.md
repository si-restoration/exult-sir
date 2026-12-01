# Live windows: keep playing with windows open

Branch `feature/live-windows`. Card: `.agents/tasks/pm/cards/live-windows.md` (local).

## What it does

The option **Pause while windows are open** (Options, Game engine) decides whether the world stops
while the Inventory, the Quest Journal, the container list views and the paperdolls are open.

- **On** (default, as stock): opening one of them holds the world still.
- **Off**: they stay open as panels over the running game. Time and weather move, NPCs keep to
  their schedules, the party keeps walking and you can walk the Avatar with the mouse beside a
  window.

Options, Save / Load, Cheats, the game menu and every dialog stay modal whatever the option says.

## How it works

The option is the stock key `config/gameplay/gumps_dont_pause_game` (the Classic Options gump calls
it "Gumps pause game"). No new config key is added; the themed Options row is relabelled with
exultmsg 0x11C0 and its help 0x11C1.

The Inventory, the container list views and the paperdolls were already non-modal gumps: the
`Gump_manager` pauses the time queue for them only when the option is on. Only the themed Quest
Journal ran its own modal loop (`Gump_manager::do_modal_gump`), so only it changes.

With the option off, `Mui::open_quest_journal()` creates the journal on the heap, calls
`Mui_window::set_live(true)` and adds it to the gump chain with `Gump_manager::add_gump`. The
existing pause bookkeeping then applies, exactly as for the Inventory. A second press of the
Journal key closes it. A live `Mui_window`:

- is not modal (`is_modal()` false) and draws no scrim, so the world is not dimmed;
- claims no game-coordinate point in `has_point()`. Instead `Handle_event` (exult.cc) first offers
  mouse, wheel and text events to the live windows (`Mui_window::live_event`). A press on the
  frame or an open popup goes to the window, and the window keeps the following moves and the
  release. Everything else goes to the game;
- takes Escape, Tab, Enter and Space, every key while a text field or key capture has the focus,
  and every key while a popup is open (`handle_kbd_event`). Other keys (walking, hot keys) reach
  the key bindings;
- is stepped once per main-loop frame by `Gump_manager::update_gumps()` → `update_gump()`, which
  runs the same per-frame `run()` the modal loop calls (pending actions, hover, tooltips, caret,
  the test driver). When the window is done it removes and deletes itself there, outside any
  widget callback;
- is deleted by `close_all_gumps()` like any non-persistent gump (for example when usecode closes
  every gump, or the Avatar dies).

With the option on, or in the Classic style (no themed journal), the old modal path runs and
nothing changes.

Why this design: the alternative, making `do_modal_gump` advance the world itself, would have
duplicated the main loop and its pause rules and still kept input exclusive. Joining the gump
chain reuses the stock option and the stock bookkeeping, so the journal behaves like the Inventory.

## Data formats and config keys

- Config: `config/gameplay/gumps_dont_pause_game` (stock, `yes` = do not pause). Default `no`.
- exultmsg: 0x11C0 "Pause while windows are open", 0x11C1 its help (block `live-windows`,
  0x11C0-0x11CF, `docs/sir/registry.md` section 17).
- No data files, key actions, intrinsics, save files or `flx.in` entries.

## Tests

- `tools/mui/tests/live-windows.mui` (run by `tools/mui/tests/run.sh`): the journal is modal and
  the clock and an NPC stand still with the option on; with it off, the Inventory and the journal
  are open while the clock advances, an NPC walks and a held right button beside the window walks
  the Avatar; clicks on the frame go to the window; Tab and Escape reach the window; the Journal
  key toggles it; turning the option on brings back the stock pause; the themed Options row is
  found by its new label; Classic opens no live window.
- Stock-unchanged proof: `classic.mui` gump dumps from a base build (412cb4144) and this branch
  compare identical (`classic-compare.py`), and doctor state dumps
  (`tools/test/run-headless.sh -D`, option off, Classic style) differ only in the git revision line.

The script holds the world (`pause-world on`) between its timed checks, because Serpent Isle's
opening runs a few seconds of world time into a new game, closes every gump and starts a scene.

## Timings

No render path changes: a live window paints into the same UI layers as before and is repainted
only when `run()` reports a change. The UI budget is measured at integration for the batch.

## Known problems and limits

- Combat does not pause by itself; the option alone decides (as for the stock gumps).
- No auto-fade while walking; the existing menu opacity applies.
- The controller does not get a new binding to switch focus between the game and a live window;
  a live window takes the pad as the Inventory does (`Gump_manager::pad_gump`).
- Usecode that closes every gump (an egg, a scene) closes a live journal as it closes the Inventory.
- Only the Quest Journal runs live. Options, Save / Load, Cheats, the game menu and dialogs stay
  modal by design.

## What's next

- James to confirm the assumed choices on the card (which windows, combat, see-through, controller).
- New windows (paperdolls follow-ups, readable books, a world map) can use `set_live(true)` from
  the start.
