# UI frame-timing scripts

Scripts for the frame counter (docs/ui-frame-timing.md). Each opens one window, holds it, moves focus or scrolls
for a set number of frames, and prints the per-frame numbers when the engine runs with `EXULT_UI_FRAME_TIMING=1`.
Without that variable they only run the scenario.

Environment (all required; the bench kit's `go-ui.sh` sets them):
`STYLE` ultima (Classic: Enhanced) or modern, `W` and `H` the game area, `UI_HOLD` frames to hold,
`UI_STEPS` frames after each key press or wheel turn.

Phases (`ui-phase`): `open` is the frames from the open command to the first stable window, `hold` is a window
nobody touches (rule 9: no work), `act` is the frames after each key press or wheel turn.

Run through `.agents/tasks/hygiene/perf2/go-ui.sh`, not `tools/mui/tests/run.sh`: that runner does not set the
environment and has no bench settings, so these scripts are not part of its default set.
