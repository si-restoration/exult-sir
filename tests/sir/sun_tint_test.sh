#!/bin/zsh
# Sun tint headless scenario (feature/sun-tint, docs/sun_tint.md). Needs Serpent Isle and the SIR mod checkout
# (its tools/test/run-headless.sh, SIR_ROOT, default the folder that holds tools/exult-src). Never opens a window,
# never installs, never touches the user's saves or config.
#   tests/sir/sun_tint_test.sh [BASE_EXULT]
# 1. Light fade: at 23:00 in Classic, a lit torch switches the night palette; with the tint on it fades in 0.4-1.2 s.
# 2. Tint on: the shot at 06:00 differs from the one with the option off, and its mean luminance is within 3%.
# 3. Off is stock: with BASE_EXULT (a build without the feature), the shots with the option off show the same palette
#    at 06:00, 12:00, 18:00 and 23:00, in Classic and with shaded light (see step 3 for what is compared).
set -u
HERE=${0:A:h}
ENGINE=${HERE:h:h}
SIR_ROOT=${SIR_ROOT:-${ENGINE:h:h:h}}
EXULT=$ENGINE/exult
BASE=${1:-}
OUT=${OUT:-${TMPDIR:-/tmp}/sun-tint-test-run}
rm -rf "$OUT"
mkdir -p "$OUT"
fails=0
unset EXULT_SHADED_LIGHT EXULT_SHADED_COLOUR EXULT_SHADED_SUN EXULT_SHADED_WEATHER EXULT_SUN_TINT EXULT_SUN_TINT_LOG
# shot NAME BINARY HOUR MODE TINT: one headless run, the screen dump in $OUT/NAME/shaded-0-screen.png.
shot() {
	local name=$1 bin=$2 hour=$3 mode=$4 tint=$5
	(
		export EXULT_SHADED_HOUR=$hour EXULT_SHADED_TELEPORT=946,1760,0 EXULT_SHADED_DUMP=$OUT/$name
		export EXULT_SHADED_DUMP_AT=9000 EXULT_SHADED_DUMP_SCREEN=1 EXULT_TEST_VIDEO=960x600
		[[ $tint != - ]] && export EXULT_SUN_TINT=$tint
		if [[ $mode == classic ]]; then export EXULT_SHADED_LIGHT=0
		else export EXULT_SHADED_LIGHT=1 EXULT_SHADED_COLOUR=force EXULT_SHADED_SUN=1 EXULT_SHADED_WEATHER=1; fi
		cd "$SIR_ROOT" && tools/test/run-headless.sh -e "$bin" -u "$HERE/sun_tint_fade.uc" -t 25 0x1F94
	) > "$OUT/$name.log" 2>&1
}
# 1. The light fade.
(
	export EXULT_SHADED_LIGHT=0 EXULT_SHADED_DUMP=$OUT/fade EXULT_SHADED_DUMP_AT=12000 EXULT_SHADED_HOUR=23
	export EXULT_SUN_TINT=60 EXULT_SUN_TINT_LOG=1
	cd "$SIR_ROOT" && tools/test/run-headless.sh -e "$EXULT" -u "$HERE/sun_tint_fade.uc" -t 15 0x1F93
) > "$OUT/fade.log" 2>&1
start=$(sed -n 's/^SUN-TINT: light fade .* at \([0-9]*\)$/\1/p' "$OUT/fade.log" | head -1)
done_at=$(sed -n 's/^SUN-TINT: light fade done, palette .* at \([0-9]*\)$/\1/p' "$OUT/fade.log" | head -1)
if [[ -n $start && -n $done_at ]] && (( done_at - start >= 400 && done_at - start <= 1200 )); then
	echo "SUN-TINT-TEST PASS light fade $((done_at - start)) ms"
else
	echo "SUN-TINT-TEST FAIL light fade (start ${start:-none}, done ${done_at:-none}; $OUT/fade.log)"
	fails=$((fails + 1))
fi
grep -q "HEADLESS: result PASS" "$OUT/fade.log" || { echo "SUN-TINT-TEST FAIL fade run ($OUT/fade.log)"; fails=$((fails + 1)); }
# 2. The tint on at 06:00.
shot on-off "$EXULT" 6 classic off
shot on-60 "$EXULT" 6 classic 60
python3 - "$OUT/on-off/shaded-0-screen.png" "$OUT/on-60/shaded-0-screen.png" <<'PY' || fails=$((fails + 1))
import sys
from PIL import Image
a, b = (list(Image.open(p).convert("RGB").getdata()) for p in sys.argv[1:3])
lum = lambda px: sum(0.299 * r + 0.587 * g + 0.114 * bb for r, g, bb in px) / len(px)
la, lb = lum(a), lum(b)
ok = a != b and abs(lb - la) / la <= 0.03
print(f"SUN-TINT-TEST {'PASS' if ok else 'FAIL'} tint on at 06:00: changed {a != b}, luminance {la:.1f} -> {lb:.1f}")
sys.exit(0 if ok else 1)
PY
# 3. Off is stock. The world is not still between runs (people walk, clouds move), so frames are not compared pixel
# for pixel: in Classic every colour on screen must be one the base frame shows (a tint, even a weak one, changes
# nearly all of them), and with shaded light the colour tables built from the palette and the ambient must match.
if [[ -n $BASE ]]; then
	for mode in classic shaded; do
		for h in 6 12 18 23; do
			shot base-$mode-$h "$BASE" $h $mode -
			shot new-$mode-$h "$EXULT" $h $mode -
			if python3 - "$OUT/base-$mode-$h" "$OUT/new-$mode-$h" $mode <<'PY'; then
import sys
from pathlib import Path
from PIL import Image
base, new, mode = Path(sys.argv[1]), Path(sys.argv[2]), sys.argv[3]
a, b = (list(Image.open(d / "shaded-0-screen.png").convert("RGB").getdata()) for d in (base, new))
sa, sb = set(a), set(b)
fwd, back = sum(p in sa for p in b) / len(b), sum(p in sb for p in a) / len(a)
if mode == "classic":
    ok = fwd >= 0.999 and back >= 0.999
else:
    keep = lambda d: [l for l in (d / "shaded-0-info.txt").read_text().splitlines() if l.startswith(("colour lut", "ambient Y", "palette Y", "ramp stops"))]
    ok = keep(base) == keep(new) and len(keep(new)) > 3 and fwd >= 0.9 and back >= 0.9
print(f"colours shared {fwd:.4f} / {back:.4f}")
sys.exit(0 if ok else 1)
PY
				echo "SUN-TINT-TEST PASS off is stock: $mode $h:00"
			else
				echo "SUN-TINT-TEST FAIL off differs from the base: $mode $h:00 ($OUT)"
				fails=$((fails + 1))
			fi
		done
	done
else
	echo "SUN-TINT-TEST info no BASE_EXULT: the stock comparison was skipped"
fi
echo "SUN-TINT-TEST DONE $fails fail"
exit $((fails > 0))
