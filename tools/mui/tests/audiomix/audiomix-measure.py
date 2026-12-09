#!/usr/bin/env python3
"""Measure the disk audio output of an audiomix-run.sh run (docs/audio_mix.md).

  audiomix-measure.py fade RAWFILE on|off     music crossfade: length and curve of each fade
  audiomix-measure.py pos  RAWFILE on|off     positional sound: left and right level of each effect

RAWFILE is what SDL's disk audio driver wrote: signed 16 bit little endian, stereo, 44100 Hz. Prints one line per
measurement and "AUDIOMIX PASS n" or "AUDIOMIX FAIL n" lines for the checks. Exit status 1 if any check fails.
"""
import sys

import numpy as np

RATE = 44100
HOP = RATE // 100     # 10 ms
WIN = RATE // 50      # 20 ms
FULL = 0.5 * 32767    # amplitude of every test tone before any gain

fails = 0
passes = 0


def check(ok, what, got=""):
    global fails, passes
    if ok:
        passes += 1
    else:
        fails += 1
    print(f"AUDIOMIX {'PASS' if ok else 'FAIL'} {what} {got}".rstrip())


def load(path):
    raw = np.fromfile(path, dtype="<i2")
    if raw.size < RATE:
        print(f"AUDIOMIX FAIL {path} holds {raw.size} samples; the audio driver wrote nothing")
        sys.exit(1)
    return raw[: raw.size // 2 * 2].reshape(-1, 2).astype(np.float64)


def envelope(x, hz):
    """Amplitude of the tone at hz in x (one channel), every 10 ms, over a 20 ms window."""
    t = np.arange(x.size) / RATE
    z = x * np.exp(-2j * np.pi * hz * t)
    c = np.concatenate(([0], np.cumsum(z)))
    idx = np.arange(0, x.size - WIN, HOP)
    return 2 * np.abs(c[idx + WIN] - c[idx]) / WIN


def intervals(env, floor):
    """Runs where env is above floor, runs closer than 150 ms joined."""
    on = env > floor
    runs = []
    start = None
    for i, v in enumerate(on):
        if v and start is None:
            start = i
        elif not v and start is not None:
            runs.append([start, i - 1])
            start = None
    if start is not None:
        runs.append([start, len(on) - 1])
    joined = []
    for r in runs:
        if joined and r[0] - joined[-1][1] < 15:
            joined[-1][1] = r[1]
        else:
            joined.append(r)
    return [r for r in joined if r[1] - r[0] >= 20]


def fall(env, run, plateau):
    """(ms from 90% to 10%, ms from 98% to 2%, level at 25/50/75% of the way down) of the end of a run."""
    seg = env[max(run[0], run[1] - 300): run[1] + 40]    # The last 3 s of the run.
    hi = max(i for i, v in enumerate(seg) if v > 0.9 * plateau)
    lo = next((i for i in range(hi, len(seg)) if seg[i] < 0.1 * plateau), len(seg) - 1)
    top = max(i for i, v in enumerate(seg) if v > 0.98 * plateau)
    bot = next((i for i in range(top, len(seg)) if seg[i] < 0.02 * plateau), len(seg) - 1)
    pts = [seg[int(top + (bot - top) * f)] / plateau for f in (0.25, 0.5, 0.75)]
    return (lo - hi) * 10, (bot - top) * 10, pts


def rise(env, run, plateau):
    seg = env[max(0, run[0] - 40): min(run[1] + 1, run[0] + 300)]    # The first 3 s of the run.
    lo = max(i for i, v in enumerate(seg) if v < 0.1 * plateau)
    hi = next((i for i in range(lo, len(seg)) if seg[i] > 0.9 * plateau), len(seg) - 1)
    bot = max(i for i, v in enumerate(seg) if v < 0.02 * plateau)
    top = next((i for i in range(bot, len(seg)) if seg[i] > 0.98 * plateau), len(seg) - 1)
    pts = [seg[int(bot + (top - bot) * f)] / plateau for f in (0.25, 0.5, 0.75)]
    return (hi - lo) * 10, (top - bot) * 10, pts


def mode_fade(path, expect):
    mono = load(path).sum(axis=1) / 2
    tones = {101: 300, 102: 900, 103: 500}
    runs = []
    for num, hz in tones.items():
        env = envelope(mono, hz)
        plateau = float(np.percentile(env, 99))
        check(plateau > 0.2 * FULL, f"track {num} ({hz} Hz) is heard", f"plateau {plateau:.0f}")
        for r in intervals(env, 0.03 * plateau):
            runs.append((r[0], num, env, r, plateau))
    runs.sort(key=lambda r: r[0])
    order = [r[1] for r in runs]
    check(order == [101, 102, 103, 101], "tracks play in the order started", str(order))
    if order != [101, 102, 103, 101]:
        return
    # Transitions: A to B (explore to combat: 1000 out, 1500 in), B to C (combat to explore: 500 out, 2000 in), C to A (cut).
    wanted = [("explore->combat", 1000, 1500), ("combat->explore", 500, 2000), ("explore->explore", 0, 0)]
    for k, (name, out_ms, in_ms) in enumerate(wanted):
        a, b = runs[k], runs[k + 1]
        f90, f98, fpts = fall(a[2], a[3], a[4])
        r90, r98, rpts = rise(b[2], b[3], b[4])
        print(f"AUDIOMIX MEASURE {name}: out 90-10% {f90} ms (98-2% {f98} ms), in 90-10% {r90} ms (98-2% {r98} ms), "
              f"curve out {['%.2f' % p for p in fpts]} in {['%.2f' % p for p in rpts]}")
        if expect == "on" and out_ms:
            # A straight fade of T ms takes 0.8 T from 90% to 10%; the 20 ms window and 40 ms tick are the tolerance.
            check(abs(f90 - 0.8 * out_ms) <= 100, f"{name} fade out length", f"{f90} ms, want {0.8 * out_ms:.0f}")
            check(abs(r90 - 0.8 * in_ms) <= 150, f"{name} fade in length", f"{r90} ms, want {0.8 * in_ms:.0f}")
            check(all(abs(p - w) <= 0.12 for p, w in zip(fpts, (0.75, 0.5, 0.25))), f"{name} fade out is a straight line", str(fpts))
            check(all(abs(p - w) <= 0.12 for p, w in zip(rpts, (0.25, 0.5, 0.75))), f"{name} fade in is a straight line", str(rpts))
            # The new track starts when the old one is silent: no long overlap and no long gap.
            gap = (b[0] - a[3][1]) * 10
            check(abs(gap) <= 160, f"{name} old track ends where the new one starts", f"{gap} ms")
        else:
            # A cut: the stock behaviour (option off), or two tracks of one state.
            check(f90 <= 50 and r90 <= 50, f"{name} is a cut", f"out {f90} ms, in {r90} ms")
    # Stings: 1200 Hz bursts after the music, full then half volume; the third event has no rule. None with the option off.
    both = load(path)
    env = np.maximum(envelope(both[:, 0], 1200), envelope(both[:, 1], 1200))
    stings = intervals(env, 0.05 * FULL)
    got = [round(float(np.mean(env[r[0] + 8: max(r[0] + 9, r[1] - 8)])) / FULL, 2) for r in stings]
    print(f"AUDIOMIX MEASURE stings: {got}")
    if expect == "on":
        check(len(got) == 2 and abs(got[0] - 1.0) <= 0.05 and abs(got[1] - 0.5) <= 0.05, "stings play at their volume", str(got))
    else:
        check(not got, "no stings with the option off", str(got))


def bursts(mono_env, floor):
    return intervals(mono_env, floor)


def stock_numbers(dx, dy):
    sqr = dx * dx + dy * dy
    if sqr > 24 * 24:
        return None
    dist = sqr * 256 // (24 * 24)
    bal = int((dx * 2) * 32 / 5)    # C division truncates towards zero
    return dist, bal


def model_numbers(dx, dy):
    # positional_sound.txt of this test: range 16, linear, pan_width 8.
    d2 = dx * dx + dy * dy
    if d2 > 16 * 16:
        return None
    dist = int((d2 ** 0.5) * 256 / 16)
    bal = max(-256, min(256, int(dx * 256 / 8)))
    return dist, bal


def levels(numbers):
    if numbers is None:
        return 0.0, 0.0
    dist, bal = numbers
    l = r = 256
    if bal < 0:
        r = 0 if bal < -256 else bal + 256
    elif bal > 0:
        l = 0 if bal > 256 else 256 - bal
    return (256 - dist) * l / 65536, (256 - dist) * r / 65536


def mode_pos(path, expect):
    data = load(path)
    envs = [envelope(data[:, c], 1200) for c in (0, 1)]
    total = np.maximum(envs[0], envs[1])
    runs = bursts(total, 0.01 * FULL)
    # What the script plays, in order: sound, dx, dy, and whether the data keeps it centred (only with the option on).
    plan = [(900, 0, 0), (900, -6, 0), (900, 6, 0), (900, 3, 0), (900, 8, 0), (900, 14, 0), (900, -14, 0), (900, 0, 10),
            (900, 30, 0), (906, 6, 0), (900, None, None)]
    expected = []
    for snd, dx, dy in plan:
        if dx is None or (snd == 906 and expect == "on"):
            expected.append((1.0, 1.0))
        else:
            expected.append(levels((model_numbers if expect == "on" else stock_numbers)(dx, dy)))
    audible = [e for e in expected if e[0] > 0.004 or e[1] > 0.004]
    check(len(runs) == len(audible), "one burst for each sound that can be heard", f"{len(runs)} bursts, want {len(audible)}")
    if len(runs) != len(audible):
        return
    k = 0
    levels_heard = []
    for (snd, dx, dy), exp in zip(plan, expected):
        label = f"sound {snd} at {dx},{dy}" if dx is not None else f"sound {snd} with no position"
        if exp[0] <= 0.004 and exp[1] <= 0.004:
            print(f"AUDIOMIX MEASURE {label}: out of hearing")
            continue
        run = runs[k]
        k += 1
        mid = slice(run[0] + 8, max(run[0] + 9, run[1] - 8))
        gl = float(np.mean(envs[0][mid])) / FULL
        gr = float(np.mean(envs[1][mid])) / FULL
        print(f"AUDIOMIX MEASURE {label}: left {gl:.3f} right {gr:.3f} (want {exp[0]:.3f} {exp[1]:.3f})")
        check(abs(gl - exp[0]) <= 0.03 and abs(gr - exp[1]) <= 0.03, f"{label} left and right level", f"{gl:.3f} {gr:.3f}")
        if dx is not None and not (snd == 906 and expect == "on"):
            if dx < 0:
                check(gl > gr, f"{label} is louder on the left", f"{gl:.3f} {gr:.3f}")
            elif dx > 0:
                check(gr > gl, f"{label} is louder on the right", f"{gl:.3f} {gr:.3f}")
        levels_heard.append((dx, dy, max(gl, gr)))

    # The level falls as the source moves away from the Avatar (same side, same height).
    right = sorted((d for d in levels_heard if d[0] is not None and d[1] == 0 and d[0] > 0 and d[0] != 6), key=lambda d: d[0])
    check(all(a[2] > b[2] for a, b in zip(right, right[1:])), "level falls as the source moves further right",
          str([(d[0], round(d[2], 3)) for d in right]))


def main():
    if len(sys.argv) != 4 or sys.argv[1] not in ("fade", "pos") or sys.argv[3] not in ("on", "off"):
        print(__doc__)
        sys.exit(2)
    (mode_fade if sys.argv[1] == "fade" else mode_pos)(sys.argv[2], sys.argv[3])
    print(f"AUDIOMIX DONE {passes} pass {fails} fail")
    sys.exit(1 if fails else 0)


main()
