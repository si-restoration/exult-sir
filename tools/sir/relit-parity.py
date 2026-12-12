#!/usr/bin/env python3
"""Relit parity: our GPU port and our CPU Shaded path against Britannia Relit's own frame.

Reads <dir>/theirs-<scene>.png, ours-gpu-<scene>.png and ours-cpu-<scene>.png (window screenshots, game
960x600 at scale 1, letterboxed by the window), crops the black bars, resizes each to 960x600, leaves out the
listed regions (MASKS) and prints one table per scene:

  corr      luma correlation, our CPU path vs our GPU port, per pixel (gate >= 0.90)
  corr2     the same after a 2-pixel Gaussian blur (structure: shadows and light pools, not texture)
  dRGB      GPU port minus theirs, mean per channel (gate |d| <= 6)
  |d|       GPU port vs theirs, mean absolute difference per channel (gate <= 12)
  |d|2      the same after the 2-pixel blur
  cpu dRGB  CPU path minus theirs, mean per channel (for reference)

Exit 0 once the table is printed; the gates are marked per scene. --strict exits 1 when a scene fails.

  python3 tools/sir/relit-parity.py [--dir DIR] [--out DIR] [--strict] [--mask-file FILE]

--out writes the cropped images (<kind>-<scene>.png) for the look page. --mask-file adds regions, one per
line: "scene x0 y0 x1 y1" in 960x600 pixels (scene "all" for every scene). Needs numpy and PIL.
"""
import argparse
import os
import sys
from pathlib import Path

import numpy as np
from PIL import Image, ImageFilter

SCENES = ["night-still", "night-walk", "day-street", "fight"]
W, H = 960, 600
GATE_CORR, GATE_MEAN, GATE_ABS = 0.90, 6.0, 12.0
# Regions (x0, y0, x1, y1) not compared: their game's corner clock.
MASKS = {"all": [(880, 0, 960, 30)]}
# The calibration frames live outside the engine repo; $RELIT_CALIBRATION_DIR or --dir names them.
DEFAULT_DIR = Path(os.environ.get("RELIT_CALIBRATION_DIR", "calibration"))


def load(path: Path) -> np.ndarray:
    """Window screenshot to a 960x600 RGB array without the letterbox bars."""
    a = np.asarray(Image.open(path).convert("RGB"))
    lit = a.max(axis=2) > 0
    rows = np.where(lit.mean(axis=1) > 0.5)[0]
    cols = np.where(lit.mean(axis=0) > 0.5)[0]
    crop = a[rows.min() : rows.max() + 1, cols.min() : cols.max() + 1]
    return np.asarray(Image.fromarray(crop).resize((W, H), Image.LANCZOS))


def blur(a: np.ndarray) -> np.ndarray:
    return np.asarray(Image.fromarray(a).filter(ImageFilter.GaussianBlur(2)))


def keep_mask(scene: str) -> np.ndarray:
    keep = np.ones((H, W), bool)
    for x0, y0, x1, y1 in MASKS["all"] + MASKS.get(scene, []):
        keep[y0:y1, x0:x1] = False
    return keep


def luma(a: np.ndarray) -> np.ndarray:
    a = a.astype(float)
    return a[..., 0] * 0.2126 + a[..., 1] * 0.7152 + a[..., 2] * 0.0722


def corr(a: np.ndarray, b: np.ndarray, keep: np.ndarray) -> float:
    return float(np.corrcoef(luma(a)[keep], luma(b)[keep])[0, 1])


def diff(ours: np.ndarray, theirs: np.ndarray, keep: np.ndarray) -> tuple:
    d = ours.astype(float)[keep] - theirs.astype(float)[keep]
    return d.mean(axis=0), np.abs(d).mean(axis=0)


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--dir", type=Path, default=DEFAULT_DIR)
    ap.add_argument("--out", type=Path)
    ap.add_argument("--strict", action="store_true")
    ap.add_argument("--mask-file", type=Path)
    args = ap.parse_args()
    if args.mask_file:
        for line in args.mask_file.read_text().splitlines():
            p = line.split()
            if len(p) == 5 and not line.lstrip().startswith("#"):
                MASKS.setdefault(p[0], []).append(tuple(int(v) for v in p[1:]))
    f3 = lambda v: " ".join(f"{x:5.1f}" for x in v)
    print(f"{'scene':<12} {'corr':>5} {'corr2':>5}  {'dRGB':^17}  {'|d|':^17}  {'|d|2':^17}  {'cpu dRGB':^17}  gates")
    fails = 0
    for scene in SCENES:
        paths = {k: args.dir / f"{k}-{scene}.png" for k in ("theirs", "ours-gpu", "ours-cpu")}
        missing = [str(p) for p in paths.values() if not p.exists()]
        if missing:
            print(f"{scene:<12} missing {', '.join(missing)}")
            fails += 1
            continue
        t, g, c = (load(paths[k]) for k in ("theirs", "ours-gpu", "ours-cpu"))
        keep = keep_mask(scene)
        cc, cc2 = corr(c, g, keep), corr(blur(c), blur(g), keep)
        mean_d, abs_d = diff(g, t, keep)
        _, abs_d2 = diff(blur(g), blur(t), keep)
        cpu_d, _ = diff(c, t, keep)
        gates = [cc >= GATE_CORR, bool(np.all(np.abs(mean_d) <= GATE_MEAN)), bool(np.all(abs_d <= GATE_ABS))]
        verdict = " ".join(("pass" if ok else "FAIL") + "/" + n for ok, n in zip(gates, ("corr", "mean", "abs")))
        fails += 0 if all(gates) else 1
        print(f"{scene:<12} {cc:5.3f} {cc2:5.3f}  {f3(mean_d)}  {f3(abs_d)}  {f3(abs_d2)}  {f3(cpu_d)}  {verdict}")
        if args.out:
            args.out.mkdir(parents=True, exist_ok=True)
            for k, img in (("theirs", t), ("ours-gpu", g), ("ours-cpu", c)):
                Image.fromarray(img).save(args.out / f"{k}-{scene}.png")
    print(f"gates: corr >= {GATE_CORR}, |dRGB| <= {GATE_MEAN}, |d| <= {GATE_ABS}; scenes failing a gate: {fails}")
    return 1 if args.strict and fails else 0


if __name__ == "__main__":
    sys.exit(main())
