#!/bin/sh
# Fixed-is-v1 proof of feature/shortcut-bar-v2: run shortcutbar-floating-off.mui with the v1 build three times and with
# this build once, then compare the shortcut bar dumps (every MUI-TEST info shortbar line) and the shots. The
# dumps must match exactly; a shot pixel the two v1 runs agree on must be the same in this build. Headless,
# foreground.
#   tools/mui/tests/shortcutbar-floating-off.sh V1_WORKTREE    (the v1 worktree holds its own built ./exult)
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
ENGINE=$(cd "$HERE/../../.." && pwd)
BASE=$(cd "${1:?v1 worktree}" && pwd)
OUT=${OUT:-${TMPDIR:-/tmp}/shortcutbar-floating-off}
rm -rf "$OUT"
for who in base mine base2 base3; do
	case $who in base*) E=$BASE ;; *) E=$ENGINE ;; esac
	RUN=$OUT/run-$who SHOTS=$OUT/$who EXULT_BIN=$E/exult sh "$E/tools/mui/tests/run.sh" "$HERE/shortcutbar-floating-off.mui"
	grep "MUI-TEST info shortbar" "$OUT/run-$who/log.txt" | grep -v "^MUI-TEST info > " >"$OUT/dump-$who.txt"
done
echo "dump lines: $(wc -l <"$OUT/dump-base.txt")"
DUMPS=PASS
cmp -s "$OUT/dump-base.txt" "$OUT/dump-mine.txt" || DUMPS=FAIL
[ -s "$OUT/dump-base.txt" ] || DUMPS=FAIL
echo "FIXED-DUMPS $DUMPS"
python3 - "$OUT" "$DUMPS" <<'PY'
import glob, os, sys
from PIL import Image
out, dumps = sys.argv[1], sys.argv[2]
who = ("base", "base2", "base3", "mine")
def load(d, n):
    return Image.open(os.path.join(out, d, "after", n)).convert("RGB")
# The world animates (water, fires), so runs of the same build differ there. A pixel of this build must be one
# the v1 runs show (a pixel the bar draws is the same in every run). Every shot has the bar in its top 300 rows.
w, h = 1280, 300
bad_total = 0
worst = 0
# The icons of a few items shimmer with the palette cycle (a handful of pixels of the sextant: the same few pixels
# change colour from run to run in the v1 build itself), so up to NOISE pixels of a shot may differ.
NOISE = 100
for f in sorted(glob.glob(os.path.join(out, "base", "after", "*.png"))):
    n = os.path.basename(f)
    a, b, c, m = (load(d, n).load() for d in who)
    same = bad = 0
    for y in range(h):
        for x in range(w):
            same += 1
            bad += m[x, y] not in (a[x, y], b[x, y], c[x, y])
    print(f"{n}: {same} pixels, {bad} differ")
    bad_total += bad
    worst = max(worst, bad)
ok = worst <= NOISE and dumps == "PASS"
print("FIXED-IS-V1", "PASS" if ok else "FAIL")
sys.exit(0 if ok else 1)
PY
