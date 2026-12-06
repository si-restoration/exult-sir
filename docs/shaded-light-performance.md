# Shaded light: performance notes
Environment variables (headless tests and benchmarks; none is a config key):
| Variable | Default | Meaning |
|---|---|---|
| `EXULT_SHADED_CLOUD_STEP` | 500 | Milliseconds between the moves of the clouds' shadows. The cloud effect moves its clouds every 100 ms; every move of the lit shadows relights the whole game area, so they follow in steps (the clouds drift 2-3 px per 100 ms, the shadows are blurred over 6 px). 0 = every paint, as before. |
| `EXULT_SHADED_VERIFY` | off | Debug check: after every lit paint the whole game area is lit afresh and compared. It makes every lit frame 5 to 45 times slower. Exult prints a line at start-up when it is set; a benchmark runner must not inherit it (`bench/_run.sh` unsets it unless `BENCH_VERIFY` is set). |
| `EXULT_FRAME_TIMING` | off | Per-pass timer of the main loop: `SHOWN-TIMING`, `FRAME-TIMING`, `RUSAGE` (CPU seconds, page faults, context switches) and, with `EXULT_FRAME_TIMING_RAW=<file>`, one line per pass: time ms, pass us, shown 0/1, us before show, us in show, process CPU s. |
## What costs time
- A lit paint costs per pixel painted. A busy scene at the 20 fps animation setting paints about a third of the screen each tick, so lit frames cost several times the unlit ones (map paint with recording, light pass, colour overlay at show).
- A change of anything the whole frame depends on (a light, a slider, a cloud step, the fog drift step, a door) paints the whole game area again.
- The worker pool (`Shaded_workers`) parks its threads on a condition variable between paints; it does not spin. With `EXULT_SHADED_THREADS=1` the light pass runs on the main thread.
- `fmod` in a per-pixel loop is a libm call even when the argument is inside one world (Apple clang assumes no errno, so it calls it ahead of the test): the cloud cover and fog wrap by subtraction.
