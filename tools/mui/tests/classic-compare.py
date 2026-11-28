#!/usr/bin/env python3
"""Compare the Classic dumps of classic.mui from two builds (R12: Classic stays as it was).

    classic-compare.py BASE_DIR NEW_DIR [REPORT.md]

Each .pgm (a gump layer from dump-gump) in BASE_DIR is compared with the same name in NEW_DIR: identical files pass; when
they differ and Pillow is installed, the number and box of the differing pixels are listed.
Exit status 1 if any dump differs or is missing.
"""
from __future__ import annotations

import filecmp
import sys
from pathlib import Path


def pixel_diff(a: Path, b: Path) -> str:
    try:
        from PIL import Image, ImageChops
    except ImportError:
        return "files differ (no Pillow to count pixels)"
    ia = Image.open(a).convert("RGB")
    ib = Image.open(b).convert("RGB")
    if ia.size != ib.size:
        return f"size {ia.size} vs {ib.size}"
    diff = ImageChops.difference(ia, ib)
    box = diff.getbbox()
    count = sum(1 for px in diff.getdata() if px != (0, 0, 0))
    return f"{count} pixels differ in {box}"


def main() -> int:
    if len(sys.argv) < 3:
        print(__doc__)
        return 2
    base, new = Path(sys.argv[1]), Path(sys.argv[2])
    rows: list[tuple[str, str]] = []
    failed = False
    for a in sorted(base.glob("*.pgm")):
        b = new / a.name
        if not b.exists():
            rows.append((a.name, "missing in the new build"))
            failed = True
        elif filecmp.cmp(a, b, shallow=False):
            rows.append((a.name, "identical"))
        else:
            rows.append((a.name, pixel_diff(a, b)))
            failed = True
    lines = ["| Dump | Result |", "|---|---|"] + [f"| {n} | {r} |" for n, r in rows]
    text = "\n".join(lines) + "\n"
    print(text, end="")
    if len(sys.argv) > 3:
        Path(sys.argv[3]).write_text(text)
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
