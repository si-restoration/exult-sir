# Sleep passes time

An opt-in option: when the Avatar sleeps, the screen stays lit and the night goes by in view over a few
seconds, instead of the stock fade to black and jump of the clock. A key or a click hurries it. The game
afterwards is the same as after the stock black screen. Off by default; off is stock Exult.

Britannia Relit (https://github.com/britannia-relit/britannia-relit, GPL-2.0) showed the idea in its public
alpha: a sleep that eases the clock forward over a few seconds and can be hurried. We read its
`sleeplapse.cc`, which confirmed the hook points this feature uses. No code was taken from it: Relit steps the
clock hour by hour and lets NPCs move during the lapse, so their schedules and positions after the sleep
differ from stock, which our design rules out (see below). Thank you to the Britannia Relit team.

## The options

| Config key | Default | What it does |
|---|---|---|
| `config/gameplay/sleep_time/enabled` | `no` | `yes` shows the night going by when the Avatar sleeps. |
| `config/gameplay/sleep_time/seconds` | `10` | How many seconds a night of 8 hours takes. Clamped to 3-60; a lapse never takes less than 3 s. |

Change them in Options > Engine (the Classic game engine page: "Sleep passes time" and "Sleep length", with
3, 5, 10, 15, 20, 30 or 60 s), or in the themed Options window. The option is read each time the Avatar goes
to sleep, so a change applies to the next sleep.

## How it works

In stock Exult, `Sleep_schedule::now_what` calls the sleep usecode (function 0x622) once the Avatar lies on
the bed. The usecode fades the screen to black (`fade_palette_sleep`), moves the clock with `advance_time`
(`Game_clock::increment`: the minutes rounded to the nearest 15, the palette for the new hour, and one
`schedule_npcs` for the final hour), and leaves a script on the bed that fades back in and wakes the party
about 33 ticks later.

With the option on (`sleep_time.cc`):

1. `Sleep_time::begin()` and `Sleep_time::end(bed)` bracket the call of usecode 0x622. `begin()` notes the
   clock.
2. The usecode runs exactly as in stock, `advance_time` and its one `Game_clock::increment` included. Only
   `fade_palette_sleep` changes: it skips the palette fade; its music change stays.
3. At `end()`, if the clock moved, the lapse is queued as an entry marked `always`, and the screen is held at
   the start of the night. The queue pass that ran the usecode goes on as in stock.
4. At its first event the lapse pauses the time queue (`Time_queue::pause`, the mechanism Exult uses under
   modal gumps), so the clock, every NPC and the party, eggs, weather and every usecode script stand still.
   The scripts on the bed, the Avatar and the party (the wake-up) are taken off the queue with the delay they
   had left.
5. Being `always`, the lapse keeps running. Every 20 ms it computes a view-only time eased from the old clock
   to the new one (smoothstep: slow, faster, slow) and calls `Game_clock::preview_time`, which shows that
   time's palette with its own `Palette_transition` and touches none of the clock's fields. While previewing,
   the clock's own palette updates are held back.
6. At the end: `end_preview()`, the queue resumes, and the held scripts go back on the queue with the delay
   they had left. The wake-up script fades in as in stock (`reset_palette`), with the fade itself skipped, and
   the Avatar wakes.

Why this design: the world does exactly what it does in stock, in the same order, and then waits as it does
under a modal window. So NPC schedules and positions, eggs, weather and flags after the sleep are stock's by
construction, not by an imitation of it. The cost is that nothing moves on screen except the light: NPCs do
not walk through the night (the card's open question, answered "hold still"). A first version held the clock
jump back until the end of the lapse; the gate on the integration build caught one NPC a tile off, because
the jump then ran after the rest of the sleep usecode instead of inside it.

With the option off, `begin()` returns before arming and `take_fade` returns false, so the stock path runs.
If the clock did not move (a sleep path that never calls `advance_time`), `end()` does the fade to black the
usecode asked for and the stock path continues.

`sleep_time_core.cc` holds the maths with no game state and no SDL (rule 12): `Round_minutes` (stock's
rounding, kept for the test and for R11), `Clamp_seconds`, `Lapse_ms`, `Ease`, `Hurry_ease`, `Ticks_at` and `View_time`.

### Hurry

A key press or mouse button press while the lapse runs calls `Sleep_time::hurry()` and is swallowed, so no
other action starts mid-lapse. Presses in the first second are ignored (that click is usually the one that
closed "Pleasant dreams."). A hurried lapse eases from where it is to the end in 0.8 s.

## Ids and files

- exultmsg ids 0x1370-0x137F (registry block 30): 0x1370 "Sleep passes time:", 0x1371 its help, 0x1372
  "Sleep length:", 0x1373 its help.
- No key actions, usecode intrinsics, save files, `flx.in` entries or patch-folder data files. Nothing is
  written to saves; a save during a lapse cannot be made (input is swallowed).
- Environment: `EXULT_SLEEP_TIME_GATE=<prefix>` (Linux and macOS, for the headless gate only, below).
- New files: `sleep_time.cc/.h`, `sleep_time_core.cc/.h`, `sleep_time_test.cc`. Changed: `schedule.cc`,
  `usecode/intrinsics.cc` (`fade_palette_sleep` only), `gameclk.cc/.h`, `exult.cc`, `gumps/GameEngineOptions_gump.cc/.h`,
  `data/exultmsg.txt`, and the build files (Makefile.am, Makefile.common, msvc, iOS).

## Tests

- `make check`: `sleep_time_test` checks the rounding against a copy of the stock expression for 0-2000
  minutes, the ease and hurry curves, the lapse length and its floor, and that the view time at the end equals
  the time stock ends on over two days, midnight wrap included.
- The schedule-equivalence merge gate (SIR repo `tools/test/tests/sleep_time_run.sh`, engine with
  `--autotest`): a new game, the Avatar sleeps in the Monitor inn at 22:00 through usecode 0x622. With the
  option on and `EXULT_SLEEP_TIME_GATE` set, the engine forks when the sleep starts. The child takes the
  stock path and writes the world from an `always` queue entry queued where the parent's lapse is; the
  parent writes the world when the lapse ends, right after the queue resumes. The two come from one state,
  random numbers included, so they must be equal: clock, weather, party, every NPC's tile, frame, schedule,
  flags and properties, nearby eggs, global flags and the script count. A run across two processes cannot
  compare these, because `rand()` is seeded from the start time and the usecode picks the night's length at
  random (6-15 hours with the Avatar alone).
- 12 Dec 2026 results. feature/sleep with `--autotest`: four gate runs equal (338 lines, 298 NPCs; 8, 15, 15
  and 8 hour nights); with the option off no lapse ran and the Avatar woke; origin/master gave the same dump
  shape (388 NPC, egg and flag lines). feature/wiring-sleep (sir-integration): three gate runs equal, and two
  more with shaded light on, equal; sir-integration's own build gave the same dump shape. Negative controls:
  with the queue pause removed the gate reported the clock 15 ticks on. Earlier versions failed it too:
  holding the jump to the end of the lapse put NPC 76 a tile off (integration), and pausing in the middle of
  the queue pass that ran the usecode put NPC 63 two tiles off (master).

## Timings

The lapse adds one queue entry every 20 ms and one palette blend per step, only while it runs; with the
option off, or outside a sleep, it adds nothing. Lapse length measured headless: 3005-5871 ms for 3000-5625 ms
asked (7 to 15 hours at 3 s per night). A step counts at most 100 ms, so a stalled
frame slows the lapse instead of skipping it. The render and UI budgets are measured at integration for the
batch (tier c).

## Known limits

- Only the light changes. NPCs, the party and animations stand still during the lapse.
- Without shaded light, Exult's palettes only change in the dawn hour (05:00-06:00) and the dusk hour
  (20:00-21:00), so a night shows a constant night palette, then the dawn blend, then day. With shaded light
  (the wiring branch) the sun and moons follow the view time; the sun tint of Classic and Enhanced does not,
  and catches up when the Avatar wakes.
- Anything else that reads the clock during the lapse (a clock on screen, seasons) sees the new time, as
  it would under the stock black screen.
- Verified on Serpent Isle with the SIR mod build (retail usecode 0x622; SIR does not override it). Black Gate uses the same engine path
  (`SleepUsecode` 0x622, `advance_time`, `fade_palette_sleep`) but has not been run through the gate.
- The hurry has not been tested headless (the harness cannot press keys during a lapse); it needs a playtest.
- `EXULT_SLEEP_TIME_GATE` forks, so it is for headless test runs only, and it does nothing on Windows,
  Android or iOS.

## What's next

- R11 camping uses `Sleep_time::begin()`/`end()` and `running()` for its night by the fire.
- Shaded light: the sun and shadows follow the view time during the lapse (wiring branch).
- Run the gate on a Black Gate scenario.
