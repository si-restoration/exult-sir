#!/bin/sh
# Stock-unchanged proof of feature/shortcut-bar: run shortcutbar-off.mui with the base build twice and with
# this build once, then compare the top 80 rows of every shot. A pixel the two base runs agree on (the world
# animates, so some do not) must be the same in this build. Headless, foreground.
#   tools/mui/tests/shortcutbar-stock.sh BASE_WORKTREE    (the base worktree holds its own built ./exult)
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
ENGINE=$(cd "$HERE/../../.." && pwd)
BASE=$(cd "${1:?base worktree}" && pwd)
OUT=${OUT:-${TMPDIR:-/tmp}/shortcutbar-stock}
rm -rf "$OUT"
for who in base mine base2; do
	case $who in base*) E=$BASE ;; *) E=$ENGINE ;; esac
	RUN=$OUT/run-$who SHOTS=$OUT/$who EXULT_BIN=$E/exult sh "$E/tools/mui/tests/run.sh" "$HERE/shortcutbar-off.mui"
done
python3 - "$OUT" <<'PY'
import glob, os, sys
from PIL import Image
out = sys.argv[1]
bad_total = 0
for f in sorted(glob.glob(os.path.join(out, "base", "*.png"))):
    n = os.path.basename(f)
    a, b, m = (Image.open(os.path.join(out, d, n)).convert("RGB").load() for d in ("base", "base2", "mine"))
    w = Image.open(f).size[0]
    stable = bad = 0
    for y in range(80):
        for x in range(w):
            if a[x, y] == b[x, y]:
                stable += 1
                bad += m[x, y] != a[x, y]
    print(f"{n}: {stable} stable pixels, {bad} differ")
    bad_total += bad
print("STOCK-UNCHANGED", "PASS" if bad_total == 0 else "FAIL")
sys.exit(1 if bad_total else 0)
PY
