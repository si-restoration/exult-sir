#!/usr/bin/env python3
"""Compare two 8-bit RGB/RGBA PNG screenshots pixel by pixel (standard library only).

    png_diff.py A.png B.png [X0,Y0,X1,Y1]

Prints "same" or "differ N pixels bbox x0,y0-x1,y1"; exit 0 when same. With a rectangle (inclusive, in
pixels), only the pixels inside it are compared (books-ab/run.sh: the gump, without the live world).
"""
from __future__ import annotations

import struct
import sys
import zlib
from pathlib import Path


def read_png(path: Path) -> tuple[int, int, int, list[bytes]]:
    """Width, height, channels and the unfiltered rows of an 8-bit RGB or RGBA PNG."""
    data = path.read_bytes()
    if data[:8] != b"\x89PNG\r\n\x1a\n":
        raise ValueError(f"{path}: not a PNG")
    pos, idat, w, h, ch = 8, bytearray(), 0, 0, 3
    while pos < len(data):
        n, kind = struct.unpack(">I4s", data[pos : pos + 8])
        body = data[pos + 8 : pos + 8 + n]
        if kind == b"IHDR":
            w, h, depth, ctype, _, _, interlace = struct.unpack(">IIBBBBB", body)
            if depth != 8 or ctype not in (2, 6) or interlace:
                raise ValueError(f"{path}: only 8-bit non-interlaced RGB/RGBA")
            ch = 3 if ctype == 2 else 4
        elif kind == b"IDAT":
            idat += body
        pos += 12 + n
    raw = zlib.decompress(bytes(idat))
    stride = w * ch
    rows: list[bytes] = []
    prev = bytearray(stride)
    for y in range(h):
        start = y * (stride + 1)
        f = raw[start]
        line = bytearray(raw[start + 1 : start + 1 + stride])
        if f == 1:
            for x in range(ch, stride):
                line[x] = (line[x] + line[x - ch]) & 255
        elif f == 2:
            for x in range(stride):
                line[x] = (line[x] + prev[x]) & 255
        elif f == 3:
            for x in range(stride):
                a = line[x - ch] if x >= ch else 0
                line[x] = (line[x] + ((a + prev[x]) >> 1)) & 255
        elif f == 4:
            for x in range(stride):
                a = line[x - ch] if x >= ch else 0
                b = prev[x]
                c = prev[x - ch] if x >= ch else 0
                pa, pb, pc = abs(b - c), abs(a - c), abs(a + b - 2 * c)
                line[x] = (line[x] + (a if pa <= pb and pa <= pc else b if pb <= pc else c)) & 255
        elif f != 0:
            raise ValueError(f"{path}: bad filter {f}")
        rows.append(bytes(line))
        prev = line
    return w, h, ch, rows


def main() -> int:
    if len(sys.argv) not in (3, 4):
        print(__doc__.strip())
        return 2
    wa, ha, ca, ra = read_png(Path(sys.argv[1]))
    wb, hb, cb, rb = read_png(Path(sys.argv[2]))
    if (wa, ha) != (wb, hb):
        print(f"differ size {wa}x{ha} {wb}x{hb}")
        return 1
    x0, y0, x1, y1 = 0, 0, wa - 1, ha - 1
    if len(sys.argv) == 4:
        x0, y0, x1, y1 = (int(v) for v in sys.argv[3].split(","))
    count, bx0, by0, bx1, by1 = 0, wa, ha, -1, -1
    for y in range(max(0, y0), min(ha - 1, y1) + 1):
        la, lb = ra[y], rb[y]
        if la == lb and ca == cb:
            continue
        for x in range(max(0, x0), min(wa - 1, x1) + 1):
            if la[x * ca : x * ca + 3] != lb[x * cb : x * cb + 3]:
                count += 1
                bx0, by0, bx1, by1 = min(bx0, x), min(by0, y), max(bx1, x), max(by1, y)
    if not count:
        print("same")
        return 0
    print(f"differ {count} pixels bbox {bx0},{by0}-{bx1},{by1}")
    return 1


if __name__ == "__main__":
    sys.exit(main())
