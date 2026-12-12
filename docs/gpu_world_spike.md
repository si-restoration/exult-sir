# GPU world lighting spike (R0)

A spike, not for merging. It asks whether Britannia Relit's lighting shaders
can run on an SDL GPU device when fed by our shaded-light recorder.

## What was built
- `EXULT_SHADED_SPIKE=1` (with `EXULT_SHADED_DUMP`) makes `Shaded_light::dump`
  also write raw recorder buffers: `spike-index.u8` (palette index),
  `spike-facing.u8`, `spike-height.u16`, `spike-normal.u8`, `spike-palette.u8`
  and `spike-meta.txt` (size, sun, lights). Off by default; no change without it.
- `imagewin/gpuworld/gpuworld_spike.cc` (build: `build.sh`, macOS, SDL 3.4 and
  libpng) creates a headless Metal device, converts our height and facing
  buffers to their two G-buffer planes, and runs their `occlusion.frag`,
  `blur.frag`, `lighting.frag` and `post.frag`. It reads the result back and
  compares it with our CPU image (`normal.png`).
- Shaders are theirs, unchanged (see `shaders/README.md`). Not ported: their
  `gamerend.cc`, lightrender.cc, sounds. The CPU path is untouched and stays
  the fallback.

## Mapping from our recorder
- R (front height) = height_map / 4 (our unit is 1/16 lift, a lift is 4 px).
- G (entry height) = 0: we do not record it, so shadow rays cannot pass
  behind things. Needs a recorder change for overhangs and gaps.
- Flags: ground, top, east, south map one to one; "none" becomes UNLIT;
  rounded volumes use material Organic and our octahedral normal, decoded.
- Material is otherwise Solid: no roof, water or grass classes yet.
- Lights from our light records (pixel position, radius, colour x intensity).
- Sun from our `sun_x/y/z`, colour and sky constants from their `compute_sky`
  at full day.

## Results
See the final report of the step and `/tmp/gpu-spike-run/`. In short: the
image matches our CPU result in structure (luma correlation 0.92 by day, 0.97
at night) but not in colour: their grade is brighter and more saturated, so
a pixel tolerance on absolute colour is not met (about a third of day pixels
within 32 levels).

## Known problems and limits
- Day scene had no point lights; the night scene had three.
- MSL is compiled by the driver at pipeline creation (10 ms to 10 s, cold);
  ship a precompiled metallib (their `--metallib` option) for release.
- Only Metal was tried. No Vulkan, D3D or AMD/Intel.
- No weather, water, air, glow, bloom, CRT passes.
- Timings were taken on a loaded machine (load average 55 to 80, other
  workflows using Metal). Treat them as upper bounds.
