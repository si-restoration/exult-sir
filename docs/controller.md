# Controller (gamepad) support: world play, the map and the windows

Play the world with a gamepad: walk, use, look, drag items, fight, open the map, open the game menu (part 1). In Enhanced and Modern every themed window is used with the pad too: Options, the party inventory, the Quest Journal, Save / Load, Cheats, the Doctor, the container list view, the paperdoll, the dialogs and the conversation window (part 2, see [Windows](#windows)). Classic windows stay as in part 1.

Exult already opened every SDL3 gamepad and read the left stick. Nothing of that changed. This adds the buttons, the triggers and the right stick on the same events, and turns them into key actions.

## How it works
- Every pad button is a key with a private key code. In a keys file or the key bindings editor it is written like any key: `PAD_A`, `PAD_LB`, `Shift-PAD_LB`. A button is rebound the way a key is.
- The left trigger (LT) is the modifier of the pad, like Shift. `LT` held with LB is `Shift-PAD_LB`.
- The default map is `data/controller_map.txt` (bundled in `exult.flx`). A mod can ship its own `<PATCH>/controller_map.txt`, or `config/input/controller/map` names a file. The lines of the `world` context become key bindings (hidden from the F1 help). A keys file with no pad key at all gets them added; a keys file with any pad key is the player's own set.
- The pad standard of SDL3 applies, so Xbox, PlayStation, Switch Pro, 8BitDo and Steam Deck pads map the same way.
- With no pad, or `config/input/controller/enabled = no`, none of this runs: no key binding is added and the pad events are ignored. The left stick keeps walking either way.

## Default map (Xbox names)
| Button | Does |
|---|---|
| Left stick | Walk; a small push walks slowly, a full push runs (unchanged) |
| Right stick | Moves the cursor |
| A | Double-click at the cursor: use, talk, open, pick up |
| X | Click at the cursor: look at it. Hold and move the cursor to drag an item |
| B | Close windows; with none open, the game menu |
| Y | Combat on or off |
| Menu | Game menu |
| View | Inventory |
| LB, RB | Previous or next party member's inventory |
| RT (hold) | Snap: flick the right stick to jump the cursor to the next object in that direction |
| L3 (hold) | Radial menu: point the right stick at Inventory (up), Spellbook (right), Journal (down) or Combat (left), let go to use it |
| D-pad Up | The map |
| D-pad Left | Spellbook |
| D-pad Right | Journal |
| D-pad Down | Eat |
| LT + LB | Next combat target, nearest first. The cursor jumps to it; in combat the party attacks it |
| LT + RB | Auto-target on or off: in combat, with no live target, the nearest hostile one is chosen |
| LT + Y | Pause combat |
| LT + A | Target mode |
| LT + X | Stats |
| LT + B | Quick-save |
| LT + Menu | Save and restore |
| LT + Down | Use healing items |
| LT + View | Face stats |

In a wait for a click (the map, target mode, "use on...") A and X click where the cursor is and B cancels, as Esc does. The right stick still moves the cursor.

The names follow the pad in use. A PlayStation pad shows Cross, Circle, Square and Triangle and L1/R1/R2; a Switch pad its own letters; the Steam Deck's names are the Xbox ones with L1/R1/R2. `config/input/controller/glyphs` (`auto`, `xbox`, `playstation`, `nintendo`, `deck`) forces one. With no pad, Xbox names.

When a pad is plugged in during play, a line tells the player what A, X and B do.

## Windows
In Enhanced and Modern a themed window takes the pad's buttons as **window actions**. They never reach the key binder, so nothing in the world happens while a window has them. The `window` and `conversation` lines of `data/controller_map.txt` name them:

| Window action | Default (window) | Default (conversation) | Does |
|---|---|---|---|
| `FOCUS_UP`, `FOCUS_DOWN`, `FOCUS_LEFT`, `FOCUS_RIGHT` | D-pad, left stick | D-pad | Move the focus to the nearest control in that direction. A list, tree or grid uses Up and Down itself until its end, a slider, segmented control or number uses Left and Right; at the end the focus moves on. Held: repeats after 400 ms, every 120 ms |
| `CONFIRM` | A | A | Enter: press the button, flip the toggle, open the dropdown, take the answer, continue the page |
| `BACK` | B | B | Escape: close the list or box that is open, else the window (Options asks first when it has to) |
| `TAB_PREV`, `TAB_NEXT` | LB, RB | | The previous or next tab; with a sidebar, between the sidebar, the page and the footer |
| `PAGE_UP`, `PAGE_DOWN` | LT + RT, RT | LB or LT + RT, RB or RT | Page the focused list, else scroll the page. In a conversation Page Up opens the scroll-back |
| `SCROLL_UP`, `SCROLL_DOWN` | Right stick up, down | | Scroll the page a little |
| `SECONDARY` | X | | Inventory: pick up and put down |
| `TERTIARY` | Y | | Inventory: the row's actions |

How each window uses them:
- **Options**: LB and RB move between the tree, the controls and the footer; on the tree Left and Right close and open a group. "Revert changes" is in the footer. The 15 s "Keep these settings?" box: A keeps (unless No has the focus), B goes back, Left and Right move between No and Yes.
- **Party inventory**: LB and RB step through Group by, Sort, the tree, the list and the X; A on Group by or Sort opens the list. Y steps through the selected row's actions (Ready on, Give, Put in, Use, Drop, Show) and A runs the chosen one; Give and Put in open their list. X picks the selected item up; Up and Down choose a row, Left and Right a party member; X again puts it down there (a bag takes it in, an item puts it where that item is). B cancels.
- **Container list view and paperdoll**: they are mouse screens, so the pad moves the cursor between their items and buttons, found by the gump's own hit tests (else a short step). A double-clicks, X presses and a second X lets go (a drag), B closes, the page buttons turn the wheel.
- **Save / Load**: A on "New save" opens the name box already filled in with the Avatar's name and the date and time ("Newbie 2026-11-30 09:05"), so no keyboard is needed; A saves, B cancels. The keyboard still gets an empty box. The rename box keeps the name.
- **Dialogs**: Yes/No as the keep box; the number box: Up and Down change the number, A is OK, B is Cancel.
- **Conversation**: Up, Down, Left and Right move between the answers, A takes the focused one, B is Escape (the conversation ends), LB opens the scroll-back, Up and Down scroll it, B closes it. A continues a page. The pad keys are made into the keys of the conversation loop, so the new conversation window (`feature/ui-dialogue-panel`) gets them unchanged.

The hint lines show the pad's buttons while the pad was used last (exultmsg 0xFF0-0xFF3), the keys otherwise.

The sticks act as window actions only in the windows that stop the game (Options, the journal, Save / Load, Cheats, dialogs). Over the screens that leave the world running (the inventory, the list view, the paperdoll) the left stick still walks and the right stick still moves the cursor.

Classic gumps are not pad windows: the pad's buttons stay the world's key actions over them, as in part 1 (B closes them).

## Combat targets
LT + LB lists the hostile, living actors on screen around the Avatar, nearest first (a tie goes to the lower id so the order never flickers), and picks the one after the current target, wrapping at the end. Hostile means evil or chaotic alignment, in a fight, or after a party member. The cursor jumps onto it. In combat the Avatar attacks it the way a double-click does.

## Settings
| Key | Default | Meaning |
|---|---|---|
| `config/input/controller/enabled` | yes | Buttons, triggers, right stick. Also on the Input page of Options (themed menus): Gamepad buttons |
| `config/input/controller/deadzone` | 25 | Right stick dead zone in percent |
| `config/input/controller/cursor_speed` | 100 | Cursor speed in percent |
| `config/input/controller/glyphs` | auto | Button names in hints |
| `config/input/controller/map` | (none) | A map file to use instead of the bundled one |

## The map file
```
# context [LT+]BUTTON = ACTION [numbers]
world A     = PAD_DOUBLE_CLICK
world LT+LB = PAD_TARGET_NEXT
world UP    = USEITEM 178 0
```
Contexts: `world` (key actions, bound in the key binder), `window` and `conversation` (window actions, see [Windows](#windows)), `radial` (read, not used yet). Buttons: A B X Y VIEW MENU L3 R3 LB RB UP DOWN LEFT RIGHT SHARE RT. A bad line is skipped and reported on the console; the rest loads.

New key actions: `PAD_CLICK`, `PAD_DOUBLE_CLICK`, `PAD_CURSOR_SNAP`, `PAD_RADIAL`, `PAD_PARTY_NEXT`, `PAD_PARTY_PREV`, `PAD_TARGET_NEXT`, `PAD_AUTO_TARGET`. Their texts are exultmsg 0xFC0-0xFC7; the whole block is 0xFC0-0xFFF.

## Code
| File | Role |
|---|---|
| controller/Controller_map.{h,cc} | The map parser. No SDL. |
| controller/Pad_logic.{h,cc} | Stick shaping, cursor step, target order, snap, radial and trigger edges. No SDL, no game state |
| controller/Controller.{h,cc} | SDL events to key events, cursor, targets, hints, test hooks |
| controller/Controller_map_test.cc | Unit test (`make -C controller check`) |
| exult.cc | `Controller::observe` on every event, `Controller::tick` once a pass, `Controller::click_event` in `Get_click` |
| keys.cc | The pad key names, the key actions, the pad defaults in `LoadDefaults` |
| tools/mui/tests/controller.mui | Headless scenario with SDL's virtual Xbox gamepad |
| gumps/Gump.h, gumps/Gump_manager.cc | `pad_navigable()` and `pad_action()`; the modal loop and `pad_gump()` send the window actions; `pad_pointer_action()` for mouse-only gumps |
| gumps/Mui_window.cc, gumps/Mui_widgets.cc | Directional focus (`Pad_logic::focus_dir`), `pad_owns_vertical()`, `pad_leaves()` |
| gumps/Inventory_gump.cc | The inventory's pad actions, pick up and put down |
| gumps/Mui_dialogue.cc | Pad actions as the keys of the conversation loop |
| tools/mui/tests/controller-win-*.mui | Window walks with the virtual pad (`run.sh` runs them by name) |

## Tests
```sh
make -C controller check                                   # parser and arithmetic
.agents/tasks/controller/run-pad.sh -e <exult> -s tools/mui/tests/controller.mui    # headless, new game
```
The scenario creates an SDL virtual gamepad of the Xbox type and plays through the opening scene (about 45 s), then: checks the pad keys in the key bindings, moves the cursor with the right stick, opens a chest with A, closes it with B, picks up and drops a torch with X, opens and closes the map, cycles three monsters, turns auto-target on, walks with the left stick, opens the game menu, and checks that nothing happens with the pad turned off.

Three more scripts run the same way: `controller_off.mui` (with `-c "<controller><enabled>no</enabled></controller>"`: no pad key is bound and the buttons do nothing), `controller_badmap.mui` (with `-c "<controller><map>/tmp/bad-map.txt</map></controller>"` and a map of broken lines: they are reported and skipped, the good ones load), and `controller_stock.mui` (no pad at all, used for the leak comparison with the base build).

`controller_perf.mui` measures what the pad costs per main-loop pass (`pad bench N` times `Controller::tick`): with no pad `tick` returns on its first test (about 3 ns), with a pad in use and the sticks centred it takes about 0.2 to 0.3 microseconds. Nothing runs between passes and no thread is used, so the worker thread count does not matter.
Window scripts (run by name with `tools/mui/tests/run.sh`): `controller-win-options.mui`, `controller-win-screens.mui`, `controller-win-inventory.mui`, `controller-win-conversation.mui`, `controller-win-off.mui` (pad turned off and no pad: nothing changes) and `controller-win-classic.mui` (Classic gumps stay part 1). Each starts with `expect-pad-walk` where it fits: the four directions alone reach every control of the window from the first one.
## Limits
- Classic windows take no window actions (by decision); the world buttons work while they are open.
- No on-screen keyboard: text fields keep the keyboard. A new save gets a default name; search boxes need a keyboard.
- Between gumps (an item from a list view to the paperdoll) the pad moves the cursor only inside the gump that has it; the inventory's X / X moves items between party members and bags.
- The key bindings editor does not capture a pad press yet.
- The radial menu has four fixed entries and shows the name of the chosen entry as text. The tools bar's slots replace them when it lands.
- Touch screen, back buttons and trackpads of the Steam Deck are Steam Input's job.
- Pad glyphs appear in the connect line and the radial text. Other screen text that names keys is not changed.
