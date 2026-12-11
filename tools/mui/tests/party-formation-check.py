#!/usr/bin/env python3
"""Check the party tile logs written by party-formation.mui (log-party lines).

A line is "0:X,Y N:X,Y N:X,Y ..." (the Avatar, then each member in party order). Checks, for the logs
that exist next to the prefix given: no two people on one tile; every follower within 12 tiles of the Avatar
at the end of each walk; with walk on, the followers are spread (not all on one tile row) once the party
has more than one follower.  Standard library only.
"""
import sys
from pathlib import Path


def read(path):
    rows = []
    for line in Path(path).read_text().splitlines():
        people = {}
        for part in line.split():
            num, tile = part.split(":")
            x, y = tile.split(",")
            people[int(num)] = (int(x), int(y))
        rows.append(people)
    return rows


def main(prefix):
    fails = 0
    for name in ("off", "walk", "walk8"):
        path = Path(f"{prefix}.{name}")
        if not path.exists():
            print(f"FAIL {path} missing")
            fails += 1
            continue
        rows = read(path)
        last = rows[-1]
        avatar = last[0]
        tiles = list(last.values())
        if len(set(tiles)) != len(tiles):
            print(f"FAIL {name}: two people on one tile: {last}")
            fails += 1
        far = {n: t for n, t in last.items() if n and max(abs(t[0] - avatar[0]), abs(t[1] - avatar[1])) > 12}
        if far:
            print(f"FAIL {name}: followers more than 12 tiles from the Avatar: {far}")
            fails += 1
        if name == "walk8" and len(last) != 9:
            print(f"FAIL {name}: expected the Avatar and 8 followers, got {len(last)}")
            fails += 1
        if name != "off" and len(last) > 2:
            spread = {(t[0] - avatar[0], t[1] - avatar[1]) for n, t in last.items() if n}
            if len(spread) < len(last) - 1:
                print(f"FAIL {name}: followers share an offset from the Avatar")
                fails += 1
        print(f"ok {name}: {len(rows)} lines, Avatar {avatar}, {len(last) - 1} followers")
    print("party-formation-check:", "PASS" if not fails else f"{fails} FAIL")
    return 1 if fails else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1]))
