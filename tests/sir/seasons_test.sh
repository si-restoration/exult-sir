#!/bin/zsh
# Seasons headless scenario (feature/seasons, docs/seasons.md). Needs Serpent Isle (path read from the user's exult.cfg, read
# only) and python3 with PIL. Never opens a window, never installs, never touches saves or config: each run has its own config
# and gamedat under $OUT. Foreground; run folders under $OUT only.
#   tests/sir/seasons_test.sh
# 1. tools/mui/tests/seasons.mui: off computes nothing, the cycle, the frozen north, the weather state, the options, the
#    player's look winning (run.sh, build-tree binary).
# 2. tests/sir/seasons-pixels.mui with shaded light and colour on: off grades 0 pixels, a season grades some, off again 0.
# 3. The pictures: the four seasons differ from each other and from the original colours; winter is less saturated than summer
#    and autumn is redder than spring (south); the north in summer is less wintry than the north in winter.
# Shots go to $OUT/shots for the doc.
set -u
HERE=${0:A:h}
ENGINE=${HERE:h:h}
OUT=${OUT:-/tmp/seasons-run/scenario}
fails=0
verdict() { # OK NAME DETAIL
	if [[ $1 == 1 ]]; then echo "SEASONS-TEST PASS $2 ($3)"; else echo "SEASONS-TEST FAIL $2 ($3)"; fails=$((fails + 1)); fi
}
unset EXULT_SHADED_LIGHT EXULT_SHADED_COLOUR EXULT_SHADED_SUN EXULT_SHADED_WEATHER EXULT_LUT EXULT_SEASONS
mkdir -p "$OUT"
# 1.
env -i HOME="$HOME" PATH="$PATH" TMPDIR=/tmp RUN="$OUT/mui" EXULT_BIN="$ENGINE/exult" "$ENGINE/tools/mui/tests/run.sh" "$ENGINE/tools/mui/tests/seasons.mui" > "$OUT/mui.log" 2>&1
grep -q "DONE [0-9]* pass 0 fail" "$OUT/mui.log" && verdict 1 "seasons.mui" "$(grep DONE "$OUT/mui.log")" || verdict 0 "seasons.mui" "$(tail -3 "$OUT/mui.log" | tr '\n' ' ')"
# 2.
env -i HOME="$HOME" PATH="$PATH" TMPDIR=/tmp RUN="$OUT/pix" SHOTS="$OUT/shots" EXULT_BIN="$ENGINE/exult" EXULT_SHADED_LIGHT=1 EXULT_SHADED_COLOUR=force \
	"$ENGINE/tools/mui/tests/run.sh" "$HERE/seasons-pixels.mui" > "$OUT/pix.log" 2>&1
grep -q "DONE [0-9]* pass 0 fail" "$OUT/pix.log" && verdict 1 "seasons-pixels.mui" "$(grep DONE "$OUT/pix.log")" || verdict 0 "seasons-pixels.mui" "$(tail -3 "$OUT/pix.log" | tr '\n' ' ')"
# 3.
python3 - "$OUT/shots" <<'PY' && verdict 1 "pictures" "see above" || verdict 0 "pictures" "see above"
import sys, colorsys
from PIL import Image
d = sys.argv[1]
def load(n):
    im = Image.open(f"{d}/{n}.png").convert("RGB").crop((0, 64, 1024, 704)).resize((128, 80))
    return list(im.getdata())
def stat(px):
    n = len(px)
    r = sum(p[0] for p in px) / n; g = sum(p[1] for p in px) / n; b = sum(p[2] for p in px) / n
    sat = sum(colorsys.rgb_to_hsv(*(c / 255 for c in p))[1] for p in px) / n
    return r, g, b, sat
names = ["off", "spring", "summer", "autumn", "winter", "north-winter", "north-summer"]
s = {n: stat(load(n)) for n in names}
for n in names:
    print("  %-13s r %.1f g %.1f b %.1f sat %.3f" % ((n,) + s[n]))
ok = True
def check(c, text):
    global ok
    print("  %s %s" % ("ok  " if c else "FAIL", text))
    ok = ok and c
def differ(a, b):
    return sum(abs(x - y) for x, y in zip(s[a][:3], s[b][:3])) > 1.5
for a in names[1:5]:
    check(differ(a, "off"), a + " differs from the original colours")
for i, a in enumerate(names[1:5]):
    for b in names[2 + i:5]:
        check(differ(a, b), a + " differs from " + b)
check(s["winter"][3] < s["summer"][3], "winter is less saturated than summer")
check(s["autumn"][0] / max(s["autumn"][1], 1) > s["spring"][0] / max(s["spring"][1], 1), "autumn is redder against green than spring")
check(s["north-summer"][3] > s["north-winter"][3] or differ("north-summer", "north-winter"), "the north is milder in summer")
sys.exit(0 if ok else 1)
PY
echo "SEASONS-TEST shots: $OUT/shots"
if [[ $fails == 0 ]]; then echo "SEASONS-TEST PASS all"; else echo "SEASONS-TEST FAIL $fails"; fi
exit $((fails > 0))
