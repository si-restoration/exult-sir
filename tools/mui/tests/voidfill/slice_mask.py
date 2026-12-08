#!/usr/bin/env python3
"""slice_mask.py FULL.msk OUT.msk [CX0 CY0 CX1 CY1]: keep only the chunks of a void_fill.msk inside a chunk rectangle.

The test fixture voidfill/void_fill.msk is the slice of the mod's mask (mod/serpent_restored/data/void_fill.msk)
round the east mountains of Serpent Isle (chunks 140..164 by 82..102, which cover the 1720x720 view at tile
2437, 1475), so the engine repo carries 13 KB of test data instead of the whole 120 KB mask.
"""
import struct
import sys

MAGIC = b"SIRVFM01"

def main() -> None:
    src, dst = sys.argv[1], sys.argv[2]
    cx0, cy0, cx1, cy1 = (int(v) for v in sys.argv[3:7]) if len(sys.argv) >= 7 else (140, 82, 164, 102)
    data = open(src, "rb").read()
    if data[:8] != MAGIC:
        sys.exit("not a void_fill.msk")
    map_num, count = struct.unpack_from("<HH", data, 8)
    kept = []
    for k in range(count):
        rec = data[12 + 66 * k:12 + 66 * (k + 1)]
        if cx0 <= rec[0] <= cx1 and cy0 <= rec[1] <= cy1:
            kept.append(rec)
    with open(dst, "wb") as f:
        f.write(MAGIC + struct.pack("<HH", map_num, len(kept)) + b"".join(kept))
    print(f"{len(kept)} of {count} chunks kept")

if __name__ == "__main__":
    main()
