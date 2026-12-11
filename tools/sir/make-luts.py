#!/usr/bin/env python3
"""Writes data/luts/<name>.cube, the 11 starter colour looks and the 4 season looks (size 17), for the light overlay's grade.

Original work, inspired by Britannia Relit; no data copied from it. Each look is a function of one colour
(r, g, b in 0..1) built from plain colour maths: lift/gamma/gain curves, channel mixing, saturation, hue shifts
and tone curves. posterize and ega snap to a fixed palette and say '# interpolation: nearest' (ours; other
tools ignore it). Output is deterministic: run it again and git shows no diff.

    python3 tools/sir/make-luts.py [OUTPUT_DIR]      (default: data/luts next to tools/)
"""
import sys
from pathlib import Path

SIZE = 17
LUMA = (0.2126, 0.7152, 0.0722)


def clamp(v, lo=0.0, hi=1.0):
    return lo if v < lo else hi if v > hi else v


def luma(c):
    return LUMA[0] * c[0] + LUMA[1] * c[1] + LUMA[2] * c[2]


def mix(a, b, t):
    return tuple(a[k] + (b[k] - a[k]) * t for k in range(3))


def saturate(c, s):
    y = luma(c)
    return tuple(y + (c[k] - y) * s for k in range(3))


def lgg(c, lift=(0, 0, 0), gamma=(1, 1, 1), gain=(1, 1, 1)):
    """Lift/gamma/gain per channel: out = (gain * (c + lift * (1 - c))) ** (1 / gamma)."""
    out = []
    for k in range(3):
        v = clamp(gain[k] * (c[k] + lift[k] * (1.0 - c[k])))
        out.append(v ** (1.0 / gamma[k]))
    return tuple(out)


def s_curve(v, amount):
    """Smoothstep blended with the identity; amount 0 = none, 1 = full."""
    return v + (v * v * (3.0 - 2.0 * v) - v) * amount


def matrix(c, m):
    return tuple(clamp(m[k][0] * c[0] + m[k][1] * c[1] + m[k][2] * c[2]) for k in range(3))


def vivid(c):
    c = saturate(c, 1.45)
    return tuple(clamp(s_curve(clamp(v), 0.35)) for v in c)


def warm_film(c):
    c = lgg(c, lift=(0.03, 0.015, 0.0), gamma=(1.0, 1.0, 1.06), gain=(1.06, 1.0, 0.9))
    c = saturate(c, 0.92)
    return tuple(clamp(0.02 + 0.97 * s_curve(v, 0.25)) for v in c)


def teal_orange(c):
    y = luma(c)
    shadow = clamp(1.0 - y * 1.6)
    high = clamp(y * 1.6 - 0.4)
    teal, orange = (0.0, 0.55, 0.6), (1.0, 0.62, 0.25)
    c = saturate(c, 1.1)
    c = tuple(c[k] + (teal[k] - c[k]) * 0.22 * shadow + (orange[k] - c[k]) * 0.22 * high for k in range(3))
    return tuple(clamp(s_curve(clamp(v), 0.3)) for v in c)


def storybook(c):
    c = saturate(c, 0.78)
    c = lgg(c, lift=(0.04, 0.035, 0.05), gamma=(1.1, 1.1, 1.1), gain=(1.0, 0.98, 0.95))
    return tuple(clamp(0.05 + 0.93 * v) for v in c)


def faded_print(c):
    c = saturate(c, 0.7)
    c = tuple(0.12 + 0.76 * v for v in c)
    return lgg(tuple(clamp(v) for v in c), gain=(1.0, 0.97, 0.9), gamma=(1.0, 1.0, 1.0))


def cross_process(c):
    r = clamp(s_curve(c[0], 0.9))
    g = clamp(s_curve(c[1], 0.45)) ** 0.95
    b = clamp(0.15 + 0.7 * c[2])
    return saturate((r, g, b), 1.25)


def bleach_bypass(c):
    y = luma(c)
    s = saturate(c, 0.45)
    contrast = tuple(clamp(s_curve(clamp(v), 0.6)) for v in s)
    return mix(contrast, (y, y, y), 0.2)


def sepia(c):
    y = s_curve(luma(c), 0.15)
    return matrix((y, y, y), ((1.07, 0, 0), (0, 0.86, 0), (0, 0, 0.62)))


def noir(c):
    y = s_curve(luma(c) ** 1.08, 0.55)
    return (y, y, y)


def _snap(v, levels):
    return round(clamp(v) * (levels - 1)) / (levels - 1)


def posterize(c):
    return tuple(_snap(v, 4) for v in c)


# The 16 EGA colours, 0..1.
EGA = [(r / 3.0, g / 3.0, b / 3.0) for (r, g, b) in (
    (0, 0, 0), (0, 0, 2), (0, 2, 0), (0, 2, 2), (2, 0, 0), (2, 0, 2), (2, 1, 0), (2, 2, 2),
    (1, 1, 1), (1, 1, 3), (1, 3, 1), (1, 3, 3), (3, 1, 1), (3, 1, 3), (3, 3, 1), (3, 3, 3))]


def ega(c):
    return min(EGA, key=lambda e: sum((e[k] - c[k]) ** 2 for k in range(3)))


def _greenness(c):
    """How much a colour is foliage or field green: 0 for greys, reds and blues, up to 1 for a strong green."""
    return clamp((c[1] - max(c[0], c[2])) * 4.0)
def season_spring(c):
    f = _greenness(c)
    c = saturate(c, 1.06)
    c = tuple(c[k] + ((0.12 * c[1] if k == 0 else 0.1 * c[1] if k == 1 else -0.05 * c[1]) * f) for k in range(3))
    return lgg(tuple(clamp(v) for v in c), lift=(0.0, 0.01, 0.015), gain=(0.99, 1.03, 1.0))
def season_summer(c):
    f = _greenness(c)
    c = saturate(c, 1.12)
    c = (c[0] + 0.06 * c[1] * f, c[1] - 0.02 * c[1] * f, c[2])
    c = lgg(tuple(clamp(v) for v in c), gain=(1.05, 1.02, 0.92))
    return tuple(clamp(s_curve(v, 0.15)) for v in c)
def season_autumn(c):
    # Greens turn to gold and rust: red rises with the green, green falls, blue sinks.
    f = _greenness(c)
    c = (c[0] + 0.42 * c[1] * f, c[1] - 0.16 * c[1] * f, c[2] - 0.12 * c[1] * f)
    c = lgg(tuple(clamp(v) for v in c), gain=(1.05, 0.98, 0.88))
    return saturate(c, 1.04)
def season_winter(c):
    # Greens go grey-brown, everything cools and loses colour, shadows lift toward blue.
    f = _greenness(c)
    y = luma(c)
    c = mix(c, (y * 1.05, y * 0.98, y * 0.92), 0.55 * f)
    c = saturate(c, 0.62)
    c = lgg(tuple(clamp(v) for v in c), lift=(0.0, 0.01, 0.035), gain=(0.93, 0.98, 1.08))
    return tuple(clamp(0.02 + 0.97 * v) for v in c)
LOOKS = {
    "vivid": (vivid, False, "saturation 1.45, a gentle S curve"),
    "warm_film": (warm_film, False, "warm lift and gain, blue pulled down, softened blacks"),
    "teal_orange": (teal_orange, False, "shadows toward teal, highlights toward orange, S curve"),
    "storybook": (storybook, False, "desaturated pastel with lifted blacks and a warm cast"),
    "faded_print": (faded_print, False, "washed-out print: low saturation, raised blacks, lowered whites, yellow cast"),
    "cross_process": (cross_process, False, "steep red, flat blue with a lifted floor, extra saturation"),
    "bleach_bypass": (bleach_bypass, False, "low saturation and high contrast, some silver"),
    "sepia": (sepia, False, "luminance through a brown matrix"),
    "noir": (noir, False, "black and white with a hard S curve"),
    "posterize": (posterize, True, "4 levels per channel, nearest"),
    "ega": (ega, True, "the 16 EGA colours, nearest"),
    "season_spring": (season_spring, False, "fresh spring: greens lifted toward yellow-green, slightly brighter"),
    "season_summer": (season_summer, False, "high summer: warm, saturated, deep greens"),
    "season_autumn": (season_autumn, False, "autumn: greens turn to gold and rust, warm cast"),
    "season_winter": (season_winter, False, "winter: low saturation, cool cast, greens go grey-brown"),
}


def _num(v):
    return f"{clamp(v):.4f}".rstrip("0").rstrip(".") or "0"


def write(path, name, fn, nearest, note):
    lines = [
        f"# {name}: {note}.",
        "# Written by tools/sir/make-luts.py: original work, inspired by Britannia Relit (no data copied).",
    ]
    if nearest:
        lines.append("# interpolation: nearest")
    lines += [f'TITLE "{name}"', f"LUT_3D_SIZE {SIZE}", "DOMAIN_MIN 0.0 0.0 0.0", "DOMAIN_MAX 1.0 1.0 1.0"]
    n = SIZE - 1
    for b in range(SIZE):
        for g in range(SIZE):
            for r in range(SIZE):
                out = fn((r / n, g / n, b / n))
                lines.append(" ".join(_num(v) for v in out))
    path.write_bytes(("\n".join(lines) + "\n").encode())


def main():
    out = Path(sys.argv[1]) if len(sys.argv) > 1 else Path(__file__).resolve().parents[2] / "data" / "luts"
    out.mkdir(parents=True, exist_ok=True)
    for name, (fn, nearest, note) in LOOKS.items():
        write(out / f"{name}.cube", name, fn, nearest, note)
    print(f"make-luts: wrote {len(LOOKS)} tables to {out}")


if __name__ == "__main__":
    main()
