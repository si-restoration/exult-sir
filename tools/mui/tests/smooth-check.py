#!/usr/bin/env python3
"""Check a smooth walking log (EXULT_GLIDE_LOG) from smooth-walk.mui.

Passes when the Avatar took glided steps, every glide lasted a sensible time, and while the
view glided the Avatar stayed put on screen (at most 2 game pixels a frame, never a tile).
Usage: smooth-check.py LOG
"""
from __future__ import annotations

import re
import sys
from pathlib import Path

STEP = re.compile(r"^\d+ STEP .* glide (\d+) ms$")
FRAME = re.compile(r"^\d+ frame \+\d+ms  view (-?\d+),(-?\d+)  actor (-?\d+),(-?\d+)  .*\(moved (-?\d+),(-?\d+)\)")
JUMP = re.compile(r"^\d+ SCROLL .* for 0 ms$")


def check(lines: list[str]) -> list[str]:
    errors: list[str] = []
    glides = [int(m.group(1)) for m in map(STEP.match, lines) if m]
    if len(glides) < 3:
        errors.append(f"only {len(glides)} glided steps (want at least 3)")
    errors += [f"glide of {ms} ms is out of 30..1000" for ms in glides if not 30 <= ms <= 1000]
    gliding_frames = 0
    after_jump = False
    for line in lines:
        if JUMP.match(line):
            after_jump = True  # a teleport or map change: the next frame may jump
            continue
        m = FRAME.match(line)
        if not m:
            continue
        vx, vy, ax, ay, mx, my = map(int, m.groups())
        if after_jump:
            after_jump = False
            continue
        if vx or vy or ax or ay:
            gliding_frames += 1
            if abs(mx) > 2 or abs(my) > 2:
                errors.append(f"Avatar moved {mx},{my} on screen in one gliding frame: {line.strip()}")
    if gliding_frames < 10:
        errors.append(f"only {gliding_frames} gliding frames (want at least 10)")
    return errors


def main() -> int:
    if len(sys.argv) != 2:
        print(__doc__)
        return 2
    path = Path(sys.argv[1])
    try:
        lines = path.read_text().splitlines()
    except OSError as exc:
        print(f"smooth-check: cannot read {path}: {exc}")
        return 1
    errors = check(lines)
    for e in errors[:20]:
        print(f"SMOOTH-CHECK FAIL {e}")
    print(f"SMOOTH-CHECK {'FAIL' if errors else 'PASS'} ({len(lines)} log lines)")
    return 1 if errors else 0


if __name__ == "__main__":
    sys.exit(main())
