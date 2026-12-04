#!/usr/bin/env python3
"""Write void_fill.msk (the tile mask read by the engine's void fill) from the black-terrain survey.

  void_fill_mask.py SURVEY_DIR OUT.msk [--radius 24]

SURVEY_DIR is .agents/tasks/black-terrain of the mod repo. It holds free4.npy (the "never bothered" black
tiles of map 0 that show from outdoor ground at 1720x720, at least 6 tiles from any cave or dungeon floor),
tilecolor.npy and scan.npz (colour of each tile). Class of a tile: 2 (rock) where grey tiles outnumber
blue ones within RADIUS tiles, else 1 (snow). Deliberate black (caves, margins, the north-west sea
rectangle) is not in free4 and is never in the mask.

File format, little endian: "SIRVFM01", u16 map, u16 chunk count, then per chunk u8 cx, u8 cy and 64 bytes:
the 256 tiles of the chunk row by row, 2 bits each (0 none, 1 snow, 2 rock), first tile in the low bits.
"""
import argparse
import struct
from pathlib import Path

import numpy as np


def box(m: np.ndarray, r: int) -> np.ndarray:
    n = m.shape[0]
    i = np.pad(m.astype(np.int32).cumsum(0).cumsum(1), ((1, 0), (1, 0)))
    a = np.arange(n)
    lo, hi = np.clip(a - r, 0, n), np.clip(a + r + 1, 0, n)
    return i[hi][:, hi] - i[lo][:, hi] - i[hi][:, lo] + i[lo][:, lo]


def main() -> None:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("survey", type=Path)
    ap.add_argument("out", type=Path)
    ap.add_argument("--radius", type=int, default=24)
    a = ap.parse_args()
    free = np.load(a.survey / "free4.npy")
    col = np.load(a.survey / "tilecolor.npy").astype(np.int32)
    black = np.load(a.survey / "scan.npz")["black"] > 0.8
    blue = (col[..., 2] - col[..., 0] > 25) & ~black
    grey = (abs(col[..., 2] - col[..., 0]) <= 14) & (abs(col[..., 1] - col[..., 0]) <= 14) & ~black
    rock = box(grey, a.radius) > 3 * box(blue, a.radius)
    cls = np.where(free, np.where(rock, 2, 1), 0).astype(np.uint8)
    n = cls.shape[0]
    recs = []
    for cy in range(n // 16):
        for cx in range(n // 16):
            t = cls[cy * 16:(cy + 1) * 16, cx * 16:(cx + 1) * 16].reshape(256)
            if not t.any():
                continue
            b = t.reshape(64, 4)
            packed = b[:, 0] | (b[:, 1] << 2) | (b[:, 2] << 4) | (b[:, 3] << 6)
            recs.append(struct.pack("<BB", cx, cy) + packed.astype(np.uint8).tobytes())
    a.out.write_bytes(b"SIRVFM01" + struct.pack("<HH", 0, len(recs)) + b"".join(recs))
    print(f"{int((cls == 1).sum())} snow tiles, {int((cls == 2).sum())} rock tiles, {len(recs)} chunks, {a.out.stat().st_size} bytes")


if __name__ == "__main__":
    main()
