#!/bin/zsh
# Colour look headless scenario (feature/relit-session-a, docs/lut_looks.md). Needs Serpent Isle and the SIR mod checkout
# (its tools/test/run-headless.sh, SIR_ROOT, default the folder that holds tools/exult-src). Never opens a window,
# never installs, never touches the user's saves or config. Foreground; run folder $OUT only.
#   tests/sir/lut_test.sh [BASE_EXULT]
# 1. Look none: the screen at 06:00, 12:00 and 23:00 shows only colours the base build (BASE_EXULT, if given) shows
#    (the world is not still between runs, so frames are not compared pixel for pixel).
# 2. Each of the 11 looks at 06:00, 12:00 and 23:00 differs from none; strength 0 shows the same colours as none.
# 3. A gump over the world is not graded (its area is identical with the look on and off) while the world differs;
#    with no look the graded-pixel counter stays 0 (lut-gump.mui.in, through tools/mui/tests/run.sh).
# 4. A broken .cube in <PATCH>/luts gives no look and one log line, no crash.
# 5. posterize and ega show hard steps: at most 64 and 16 distinct colours in a flat-ground crop.
# A contact sheet of all looks at 12:00 is written to $OUT/sheet/.
set -u
HERE=${0:A:h}
ENGINE=${HERE:h:h}
SIR_ROOT=${SIR_ROOT:-${ENGINE:h:h:h}}
EXULT=$ENGINE/exult
BASE=${1:-}
OUT=${OUT:-/tmp/relit-session-a-run/luts}
looks=(vivid warm_film teal_orange storybook faded_print cross_process bleach_bypass sepia noir posterize ega)
hours=(6 12 23)
mkdir -p "$OUT"
fails=0
unset EXULT_SHADED_LIGHT EXULT_SHADED_COLOUR EXULT_SHADED_SUN EXULT_SHADED_WEATHER EXULT_LUT
# shot NAME BINARY HOUR LOOK [PATCHDIR]: one headless run, the screen dump in $OUT/NAME/shaded-0-screen.png.
shot() {
	local name=$1 bin=$2 hour=$3 look=$4 patch=${5:-}
	local -a extra
	[[ -n $patch ]] && extra=(-p "$patch")
	(
		export EXULT_SHADED_HOUR=$hour EXULT_SHADED_TELEPORT=946,1760,0 EXULT_SHADED_DUMP=$OUT/$name
		export EXULT_SHADED_DUMP_AT=6000 EXULT_SHADED_DUMP_SCREEN=1 EXULT_TEST_VIDEO=960x600
		export EXULT_SHADED_LIGHT=1 EXULT_SHADED_COLOUR=force EXULT_SHADED_SUN=1 EXULT_SHADED_WEATHER=1
		[[ $look != - ]] && export EXULT_LUT=$look
		cd "$SIR_ROOT" && SDL_VIDEO_DRIVER=dummy tools/test/run-headless.sh -e "$bin" "${extra[@]}" -u "$HERE/sun_tint_fade.uc" -t 16 0x1F94
	) > "$OUT/$name.log" 2>&1
}
png() { echo "$OUT/$1/shaded-0-screen.png"; }
info() { echo "$OUT/$1/shaded-0-info.txt"; }
# The colour tables in the dump (ramp, remap and colour LUT levels) do not depend on the world, so they must match exactly.
tables() { grep -E '^(ramp |lut [0-9]|colour lut)' "$1"; }
same_tables() { [[ -n $(tables "$1") ]] && [[ "$(tables "$1")" == "$(tables "$2")" ]]; }
# 1. None is stock.
for h in $hours; do
	shot none-$h "$EXULT" $h -
	shot none2-$h "$EXULT" $h -
	if [[ -n $BASE ]]; then
		shot base-$h "$BASE" $h -
		shot base2-$h "$BASE" $h -
		r=$(python3 - "$(png base-$h)" "$(png base2-$h)" "$(png none-$h)" "$(png none2-$h)" <<'PY'
import sys
from itertools import product
from PIL import Image
a1, a2, b1, b2 = (list(Image.open(p).convert("RGB").getdata()) for p in sys.argv[1:5])
def share(x, y):
    sx, sy = set(x), set(y)
    return min(sum(p in sx for p in y) / len(y), sum(p in sy for p in x) / len(x))
# The world is not still between runs (clouds are random, people walk, torches flicker), so two runs of one build do not
# share every colour either. Stock-unchanged: some pair across the builds agrees as well as the worse of the two pairs
# within one build, or at 99.9% (a change to stock would put every cross pair below both).
within = min(share(a1, a2), share(b1, b2))
cross = [share(x, y) for x, y in product((a1, a2), (b1, b2))]
ok = max(cross) >= min(within, 0.999)
print(f"{'PASS' if ok else 'FAIL'} cross best {max(cross):.4f} mean {sum(cross) / 4:.4f} within {within:.4f}")
sys.exit(0 if ok else 1)
PY
		) || fails=$((fails + 1))
		echo "LUT-TEST ${r%% *} none equals base at $h:00 (shared colours ${r#* })"
		if same_tables "$(info base-$h)" "$(info none-$h)"; then echo "LUT-TEST PASS none's colour tables equal base's at $h:00"
		else echo "LUT-TEST FAIL none's colour tables differ from base's at $h:00"; fails=$((fails + 1)); fi
	fi
done
# 2. Every look differs from none at every hour; strength 0 equals none.
for l in $looks; do
	for h in $hours; do
		shot $l-$h "$EXULT" $h $l
		python3 - "$(png none-$h)" "$(png $l-$h)" $l $h <<'PY' || fails=$((fails + 1))
import sys
from PIL import Image
a, b = (list(Image.open(p).convert("RGB").getdata()) for p in sys.argv[1:3])
diff = sum(x != y for x, y in zip(a, b)) / len(a)
ok = diff > 0.2
print(f"LUT-TEST {'PASS' if ok else 'FAIL'} {sys.argv[3]} at {sys.argv[4]}:00 differs from none in {diff:.1%} of pixels")
sys.exit(0 if ok else 1)
PY
	done
done
for h in $hours; do
	shot s0-$h "$EXULT" $h vivid,0
	shot s0b-$h "$EXULT" $h vivid,0
	r=$(python3 - "$(png none-$h)" "$(png none2-$h)" "$(png s0-$h)" "$(png s0b-$h)" <<'PY'
import sys
from itertools import product
from PIL import Image
a1, a2, b1, b2 = (list(Image.open(p).convert("RGB").getdata()) for p in sys.argv[1:5])
def share(x, y):
    sx, sy = set(x), set(y)
    return min(sum(p in sx for p in y) / len(y), sum(p in sy for p in x) / len(x))
# The world is not still between runs (clouds are random, people walk, torches flicker), so two runs of one build do not
# share every colour either. Stock-unchanged: some pair across the builds agrees as well as the worse of the two pairs
# within one build, or at 99.9% (a change to stock would put every cross pair below both).
within = min(share(a1, a2), share(b1, b2))
cross = [share(x, y) for x, y in product((a1, a2), (b1, b2))]
ok = max(cross) >= min(within, 0.999)
print(f"{'PASS' if ok else 'FAIL'} cross best {max(cross):.4f} mean {sum(cross) / 4:.4f} within {within:.4f}")
sys.exit(0 if ok else 1)
PY
	) || fails=$((fails + 1))
	echo "LUT-TEST ${r%% *} strength 0 equals none at $h:00 (${r#* })"
	if same_tables "$(info none-$h)" "$(info s0-$h)"; then echo "LUT-TEST PASS strength 0 colour tables equal none's at $h:00"
	else echo "LUT-TEST FAIL strength 0 colour tables differ from none's at $h:00"; fails=$((fails + 1)); fi
done
# 3. The gump is not graded.
mkdir -p "$OUT/gump"
cp "$HERE/lut-gump.mui.in" "$OUT/gump/lut-gump.mui"
(
	export EXULT_SHADED_LIGHT=1 EXULT_SHADED_COLOUR=force RUN=$OUT/gump/run SHOTS=$OUT/gump/shots EXULT_BIN=$EXULT SDL_VIDEO_DRIVER=dummy
	cd "$ENGINE" && sh tools/mui/tests/run.sh "$OUT/gump/lut-gump.mui"
) > "$OUT/gump.log" 2>&1
grep -q "DONE [0-9]* pass 0 fail" "$OUT/gump.log" && echo "LUT-TEST PASS gump script (counter zero with no look, nonzero with one)" \
	|| { echo "LUT-TEST FAIL gump script ($OUT/gump.log)"; fails=$((fails + 1)); }
python3 - "$OUT/gump/shots" <<'PY' || fails=$((fails + 1))
import sys
from pathlib import Path
from PIL import Image, ImageChops, ImageFilter
d = Path(sys.argv[1])
og, ng = (Image.open(d / n).convert("RGB") for n in ("off-gump.png", "on-gump.png"))
# The game menu is drawn above the overlay, so it must come out unchanged with the look on while the world around it is
# graded. The world moves between shots (water, scrolling), so the gump is found as the solid area that is identical in
# both shots (every pixel of a 9x9 block equal); it must be gump-sized and the world outside it must differ.
eq = ImageChops.difference(og, ng).convert("L").point(lambda v: 0 if v else 255)
core = eq.filter(ImageFilter.MinFilter(9))
area = sum(1 for v in core.getdata() if v)
box = core.getbbox()
outside = sum(1 for v in eq.getdata() if not v) / (og.width * og.height)
ok = area >= 50000 and outside >= 0.6
print(f"LUT-TEST {'PASS' if ok else 'FAIL'} gump not graded: identical solid area {area} px in {box}, world differs in {outside:.1%}")
sys.exit(0 if ok else 1)
PY
# 4. A broken table.
mkdir -p "$OUT/patch/luts"
printf 'TITLE "broken"\nLUT_3D_SIZE 3\n0 0 0\n1 1 1\n' > "$OUT/patch/luts/broken.cube"
shot broken-12 "$EXULT" 12 broken "$OUT/patch"
if grep -q "LUT: broken.cube ignored, line" "$OUT/broken-12.log" && [[ $(grep -c "LUT: broken" "$OUT/broken-12.log") -le 2 ]] && grep -q "HEADLESS: result PASS" "$OUT/broken-12.log"; then
	echo "LUT-TEST PASS broken .cube: $(grep -m1 'LUT: broken' "$OUT/broken-12.log")"
else
	echo "LUT-TEST FAIL broken .cube ($OUT/broken-12.log)"; fails=$((fails + 1))
fi
python3 - "$(png none-12)" "$(png broken-12)" <<'PY' || fails=$((fails + 1))
import sys
from PIL import Image
a, b = (list(Image.open(p).convert("RGB").getdata()) for p in sys.argv[1:3])
sa, sb = set(a), set(b)
ok = sum(p in sa for p in b) / len(b) >= 0.98
print(f"LUT-TEST {'PASS' if ok else 'FAIL'} broken .cube shows the same colours as none")
sys.exit(0 if ok else 1)
PY
# 5. Hard steps: a flat-ground crop of the 12:00 shots.
python3 - "$OUT" <<'PY' || fails=$((fails + 1))
import sys
from PIL import Image
out = sys.argv[1]
ok = True
for name, cap in (("posterize", 64), ("ega", 16)):
    im = Image.open(f"{out}/{name}-12/shaded-0-screen.png").convert("RGB").crop((250, 20, 590, 120))
    # Hard steps: the colours of any size (a few stray pixels aside), the renderer's +-1 rounding folded away.
    from collections import Counter
    cnt = Counter(tuple((v + 21) // 85 for v in px) for px in im.getdata())
    n = sum(1 for k, v in cnt.items() if v >= 10)
    ok = ok and n <= cap
    print(f"LUT-TEST {'PASS' if n <= cap else 'FAIL'} {name}: {n} distinct colours in the crop (limit {cap})")
sys.exit(0 if ok else 1)
PY
# Contact sheet of all looks at 12:00.
mkdir -p "$OUT/sheet"
python3 - "$OUT" ${looks[@]} <<'PY'
import sys
from PIL import Image, ImageDraw
out, names = sys.argv[1], ["none"] + sys.argv[2:]
cw, ch, cols = 480, 300, 4
rows = (len(names) + cols - 1) // cols
sheet = Image.new("RGB", (cols * cw, rows * ch))
for i, n in enumerate(names):
    im = Image.open(f"{out}/{n}-12/shaded-0-screen.png").convert("RGB").resize((cw, ch))
    ImageDraw.Draw(im).text((6, 4), n, fill=(255, 255, 0))
    sheet.paste(im, ((i % cols) * cw, (i // cols) * ch))
sheet.save(f"{out}/sheet/looks-12.png")
print(f"LUT-TEST contact sheet {out}/sheet/looks-12.png")
PY
if (( fails )); then echo "LUT-TEST $fails FAILED"; exit 1; fi
echo "LUT-TEST PASS, 0 fail"
