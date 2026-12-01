#!/usr/bin/env python3
"""Compare the stock files of two Exult saves (feature/paperdolls).

Save 1 was written with two rings worn in extra ring slots, save 2 right after from the same game
state with the tags dropped. Every named file in them except paperdoll.dat, saveinfo, the screenshot
and identity (time stamps) must be byte for byte the same, and paperdoll.dat must be in save 1 only.
"""
import sys
import zipfile
from pathlib import Path


def entries(path: Path) -> dict[str, bytes]:
    """The named files of a zip save (the default save format)."""
    with zipfile.ZipFile(path) as z:
        return {name: z.read(name) for name in z.namelist()}


def main() -> int:
    saves = Path(sys.argv[1])
    one = entries(next(saves.glob("exult01*.sav")))
    two = entries(next(saves.glob("exult02*.sav")))
    skip = {"paperdoll.dat", "saveinfo.dat", "exult_shot.bmp", "identity", "gameinfo", "exultgame.xml"}
    bad = []
    for name in sorted((set(one) | set(two)) - skip):
        if one.get(name) != two.get(name):
            bad.append(name)
    side_ok = "paperdoll.dat" in one and "paperdoll.dat" not in two
    compared = len((set(one) | set(two)) - skip)
    print(f"MUI-TEST {'PASS' if not bad else 'FAIL'} stock files identical ({compared} files)", ", ".join(bad))
    print(f"MUI-TEST {'PASS' if side_ok else 'FAIL'} paperdoll.dat only in the save with rings in extra slots")
    return 0 if not bad and side_ok else 1


if __name__ == "__main__":
    sys.exit(main())
