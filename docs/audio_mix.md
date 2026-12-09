# Music crossfades, stings and positional sound
Branch `feature/audio-mix`. Cards: `.agents/tasks/pm/cards/music-crossfade.md` (phase 1, crossfades and stings) and `positional-sound.md` (phase 2), merged into one branch by the re-phasing plan because both change the mixer path. Registry: `docs/sir/registry.md` section 24.

Two options, both off by default, each with its own data file in the game's or mod's patch folder:

| Option (Options > Sound) | Key | Data file | Off, or no file |
|---|---|---|---|
| Music fades and stings | `config/audio/crossfade/enabled` | `<PATCH>/music_states.txt` | stock: music cuts, no stings |
| Sound direction and distance | `config/audio/positional/enabled` | `<PATCH>/positional_sound.txt` | stock panning and fall-off |

A file is read only when its option is on. An option row appears in Options only when the game or mod ships the file (or the option is already on), the same rule as the "Sound effects: Original / Mod version" row. With either option off, or its file missing, every call takes the stock path, so stock Exult is unchanged.

## What Exult already does (rule 13)
- **Music.** `Audio::start_music` hands a track to `MyMidiPlayer`, which plays the OGG version from `<PATCH>/music/NNN.ogg` (or the bundled names) on one mixer channel, or the XMIDI sequence through the MIDI driver. A new track stops the old one at once. Combat (`Combat_schedule::start_music_combat`), music eggs and usecode all call the same function. There is no fade anywhere. No upstream issue, PR or discussion asks for music fades or panning (searched 9 Dec 2026); the nearest, issue #609 ("Music tracks start abruptly when using non-digital music", closed), is about the first notes of a MIDI track being lost, not about changes between tracks.
- **Sound position.** `Audio::get_2d_position_for_tile` already gives every effect played at an object or tile a distance (0 to 256, the square of the screen distance over a 24 tile range) and a balance (pan), and `AudioChannel::calculate2DVolume` applies them per channel. `update_sound_effect` moves the looping sounds of animated shapes as they move. Stock's pan is mild (a source 6 tiles to the right plays at 66% left, 94% right) and its centre is the middle of the screen, not the Avatar.
- **Sound map and categories.** `sound_map.txt` remaps and gives volumes; the volume categories scale by type. Discussion #1105 (Dominus) asked that mod data not grow a second place to live: per-shape rules move towards `shape_info.txt`, and function hooks stay in one small file.

So this feature adds no new player, mixer or channel kind. The crossfade is a gain on the existing music volume (`MyMidiPlayer::set_music_gain`, applied on top of the OGG and MIDI volumes), and positional sound replaces only the two numbers `get_2d_position_for_tile` computes, in the same place, before they reach the mixer. Stings are ordinary sound effects through `play_engine_sfx`, so `sound_map.txt` and the volume categories apply to them. `music_states.txt` is a file of its own because it is about music tracks and game events, which neither `shape_info.txt` nor `sound_map.txt` describes; `positional_sound.txt` holds five numbers and a list, which are not per shape.

## Music crossfades
A *state* is a named list of track numbers (exploring, combat, town). When the music changes from a track of one state to a track of another, the old track fades out, the new one starts at silence when the old one is silent, and fades in. Two tracks of one state, an unlisted track to an unlisted track, the same track again, a stop, and anything not from the main music file (intro, endgame, the Options test track) are the stock cut. A request during a fade takes over: while fading out, the latest track is the one that will start (or, if it is the track already fading, the fade is cancelled); while fading in, a fade to the new request starts from the present level.

The fade runs on the game's time queue: one entry every 40 ms while a fade runs, and none at all otherwise. The entry is marked "always", so it runs while the game is paused. The Enhanced and Modern conversation window and modal windows hold the game in loops of their own that do not run the time queue; each calls `Audio_mix::pump`, which is one flag test when no fade runs. The fade is a straight line in level (gain in thousandths of the player's volume).

### music_states.txt
```
version 1
fade out=1000 in=1500                    # default fade, milliseconds (100 to 5000; 0 is a cut)
state explore 1-10,40                    # track numbers, ranges, commas
state combat 11,12,13
state town 20-22
transition combat->explore out=500 in=2000   # a pair's own times
transition town->explore out=0 in=0          # this pair cuts
sting quest=gwenno status=completed -> 900 volume=80
sting quest=* status=started -> 901          # any quest started
sting place=Fawn -> 902 category=interface
sting place=* -> 903                         # any place found
```
Track numbers are those the engine plays (in Serpent Isle, after the Black Gate to Serpent Isle conversion). A `#` after white space starts a comment. Bad lines are skipped with a message `AUDIOMIX: music_states.txt:LINE: reason`.

### Stings
A sting is a short sound for a journal step or a place found. The first matching rule plays.
- `quest=<id>|*` with an optional `status=` (`known`, `started`, `completed`, `failed`): when the quest journal (`questlog.cc`) records a new state for a quest. The states it finds when a game is loaded are not stings.
- `place=<name>|*`: when the world map records a place visited for the first time (a named region of `quest_places.txt`, or a point of interest). Needs the world map on.

`volume=` is 1 to 100 percent, `category=` one of the volume categories (default world). Stings need no usecode, intrinsic or save data. Usecode can already give a function a sound through `sound_map.txt` (`event=usecode_call`).

## Positional sound
Effects played at an object or a tile (`Audio::play_sound_effect(num, obj|tile)`) get their distance and pan from the model below instead of stock's numbers. Music, speech, read-aloud (TTS) and sounds with no position (interface sounds, stings) never pass through it and stay centred. Pan and level are set when the sound starts; long sounds that move are updated by the stock `update_sound_effect` calls, at the rate stock uses. Nothing polls.

The model, in tiles from the Avatar (not the screen centre):
- **distance** 0 at the Avatar, 256 at `range`, out of hearing beyond it. `quadratic` is stock's shape (falls slowly near the Avatar); `linear` falls evenly. Each level of height between the source and the Avatar adds `lift_falloff`.
- **pan** grows with the east-west offset: fully to one side at `pan_width` tiles, at `pan` percent strength.

### positional_sound.txt
```
version 1
range 24            # tiles (1 to 200); default 24, as stock
pan_width 20        # tiles to the side for a full pan (1 to 200); default 20
pan 100             # percent (0 to 100); default 100
curve quadratic     # quadratic (default, as stock) or linear
lift_falloff 8      # distance units per level of height (0 to 256); default 8
centre sfx 12,40-45 # sounds that stay centred and at full level (for example a narrator's bell)
```
An empty file (or one with only `version 1`) gives exactly stock's distance on flat ground, measured around the Avatar, with a stronger pan (`audiomix_test` checks this).

## Tests
- `make check`: `audio/audiomix_test` (parsing and errors of both files, the fade plan, the fade controller's timing and curve, the sting match, the positional model, and that the empty model matches stock's distance).
- `tools/mui/tests/audiomix-run.sh` (headless, foreground, build-tree binary only): runs `audiomix-fade.mui` and `audiomix-pos.mui` with SDL's dummy video driver and its **disk audio driver**, which writes the mixed output to a file, three times each: no data and options off (stock), data present and options off, data and options on. The tones are loose files of a throwaway mod (`tools/mui/tests/audiomix/`: tracks 101 to 103 at 300, 900 and 500 Hz, sound 900 and 906 at 1200 Hz). `audiomix-measure.py` measures each tone's level every 10 ms:
  - **fade**: each change's 90% to 10% time and its level at a quarter, half and three quarters of the way; that the old track ends where the new one starts; that two tracks of one state cut; that the stings play at their volume and that none play with the option off. With the option off every change is a cut.
  - **pos**: the left and right level of each effect against the numbers the mixer should get (stock's formula with the option off, the test file's model with it on), louder on the side of the source, quieter with distance, silent out of range, centred for sound 906 and for a sound with no position. `expect-audio-place` also checks in the engine that the option-off numbers are stock's own.

Results on 9 Dec 2026 (all 6 runs pass):

| Change (test data) | Wanted (90-10% of a straight fade) | Measured out / in | Curve out (25/50/75%) | Curve in |
|---|---|---|---|---|
| explore to combat, out 1000 in 1500 | 800 / 1200 ms | 790 / 1210 ms | 0.74 0.50 0.26 | 0.23 0.46 0.75 |
| combat to explore, out 500 in 2000 | 400 / 1600 ms | 430 / 1590 ms | 0.80 0.53 0.27 | 0.26 0.50 0.73 |
| stings: quest started (100%), place Fawn (50%), quest failed (no rule) | 1.00, 0.50, none | 1.00, 0.50, none | | |
| explore to explore | cut | 20 / 20 ms | | |
| any change, option off (with or without data) | cut, no stings | 20-40 ms, no stings | | |

| Source (tiles from the Avatar) | Stock left / right | Option on (test file) left / right |
|---|---|---|
| 0, 0 | 1.00 / 1.00 | 1.00 / 1.00 |
| 6 west | 0.94 / 0.66 | 0.63 / 0.16 |
| 6 east | 0.66 / 0.94 | 0.16 / 0.63 |
| 14 east | 0.20 / 0.66 | 0.00 / 0.13 |
| 10 south | 0.83 / 0.83 | 0.38 / 0.38 |
| 30 east | silent | silent |
| sound 906, 6 east (kept centred) | 0.66 / 0.94 | 1.00 / 1.00 |

The option-off runs, with and without the data files, give the same levels as the stock formula to within 0.005.

## Timings
Audio only; no drawing, so no render or UI budget applies. With no fade running, the cost is one flag test in the two modal loops and none in the main loop. During a fade: one time queue entry every 40 ms that sets one volume. Positional sound adds a few integer operations (and one square root for `linear`) when an effect starts or is moved. The mixer thread does no new work.

## Threads
Nothing new runs on the mixer thread. Volumes are set from the main thread through the mixer's existing locked `setVolume` and the MIDI driver's existing `setGlobalVolume`, as the Options volume sliders already do.

## Known limits
- MIDI music fades through the driver's global volume. A hardware MIDI device that ignores it cuts instead of fading.
- The fade is sequential (out, then in), not overlapping: one music player plays one track. An overlapping crossfade would need two OGG instances and is not possible for MIDI.
- A fade is cancelled when a game is loaded or the time queue is cleared, and the track starts at once.
- Indoor hearing range is not shorter (decided for v1).
- There is no music ducking under speech in this base to interact with; read-aloud and speech are untouched and stay centred.

## What's next
- Per-state fade times for specific places (a cave's own music) if the mod wants them.
- Accessibility captions can read the direction from `Audio_mix::place` (the shared piece the re-phasing plan names); the caption text itself is UI only.
