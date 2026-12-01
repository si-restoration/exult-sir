#!/usr/bin/env python3
"""Compare the saves of worldmap-stock.sh: base, base2 (the base build twice) and mine (this build)."""
import glob
import io
import struct
import sys
import zipfile
from pathlib import Path

# Written by every build with its own git revision; they differ between any two builds.
VERSION_STAMPS = {"exult.ver", "newgame.ver"}


def entries(out: Path, who: str, slot: str) -> list[tuple[str, bytes]]:
    found = sorted(glob.glob(str(out / f"run-{who}" / "saves" / f"exult{slot}*.sav")))
    if not found:
        sys.exit(f"STOCK-UNCHANGED FAIL: no save {slot} from {who}")
    data = Path(found[0]).read_bytes()
    if data[0x50:0x54] == b"PK\x03\x04":  # A zip save: the title, then the archive.
        z = zipfile.ZipFile(io.BytesIO(data))
        return [(i.filename, z.read(i)) for i in z.infolist()]
    count = struct.unpack_from("<I", data, 0x54)[0]
    res = []
    for i in range(count):
        off, length = struct.unpack_from("<II", data, 0x80 + 8 * i)
        e = data[off : off + length]
        res.append((e[:13].split(b"\0")[0].decode("latin1") if length else "", e))
    return res


def main() -> int:
    out = Path(sys.argv[1])
    bad = 0
    for slot, kind in (("03", "zip"), ("04", "flex")):
        a, b, m = (entries(out, who, slot) for who in ("base", "base2", "mine"))
        names = lambda x: [k for k, _ in x]  # noqa: E731
        print(f"{kind}: entries base {len(a)}, mine {len(m)}")
        if names(a) != names(m):
            print("  names differ:", sorted(set(names(a)) ^ set(names(m))))
            bad += 1
        if any("worldmap" in k for k in names(m)):
            print("  worldmap.dat entry in a save made with the map off")
            bad += 1
        stable = 0
        for (ka, ea), (_, eb), (_, em) in zip(a, b, m):
            if ka.lower() in VERSION_STAMPS:
                print(f"  entry {ka!r} is the build's version stamp (git revision; not compared)")
            elif ea == eb:
                stable += 1
                if em != ea:
                    print(f"  entry {ka!r} differs")
                    bad += 1
            else:
                print(f"  entry {ka!r} varies between the base runs (not compared)")
        print(f"  {stable} of {len(a)} entries stable between the base runs")
    print("STOCK-UNCHANGED", "PASS" if bad == 0 else "FAIL")
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
