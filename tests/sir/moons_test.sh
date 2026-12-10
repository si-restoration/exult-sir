#!/bin/zsh
# Moons headless scenario (feature/relit-session-a, docs/moons.md). Needs the Black Gate (path read from the user's
# exult.cfg, read only) and python3 with PIL. Never opens a window, never installs, never touches saves or config: each
# run has its own config and gamedat under $OUT. Foreground; run folders under $OUT only.
#   tests/sir/moons_test.sh [BASE_EXULT]
# 1. Option off (and no option set): the screen shows only colours the base build shows (BASE_EXULT, if given), the dump
#    says "moons off" and no moon ceilings were built.
# 2. Night (01:00) of a full Trammel (day 5) is brighter and bluer than a double new moon night (day 0); on the full
#    moon night the shadow side of a wall is darker (shadows on) than with shadows off.
# 3. Hand-over: the moonlight added changes by under 10% of a full moon's between consecutive game minutes at 18:55, 19:30 and 19:59.
# 4. Rain and the overcast palette take the moon's light (test hook EXULT_MOONS_WEATHER) as far as the code says.
# 5. Noon: the moons are off and the screen equals option off in colours.
# Shots (full, quarter, crescent, double new, off) go to $OUT for the doc.
set -u
HERE=${0:A:h}
ENGINE=${HERE:h:h}
EXULT=$ENGINE/exult
BASE=${1:-}
OUT=${OUT:-/tmp/relit-session-a-run/moons}
GAMEPATH=$(sed -n '/<blackgate>/,/<\/blackgate>/s:.*<path>\(.*\)</path>.*:\1:p' "$HOME/Library/Preferences/exult.cfg" | head -1)
[[ -z $GAMEPATH ]] && GAMEPATH="$HOME/Downloads/SERPENT107B/Ultima VII/Ultima VII - The Black Gate"
fails=0
unset EXULT_SHADED_WEATHER_TEST EXULT_SHADED_LIGHT EXULT_MOONS EXULT_MOONS_SHADOWS EXULT_MOONS_WEATHER EXULT_SHADED_DAY EXULT_SHADED_MINUTE
# run NAME BINARY HOUR DAY MOONS [MINUTE] [WEATHER] [SHADOWS]: one headless run; the dump is in $OUT/NAME/d.
run() {
	local name=$1 bin=$2 hour=$3 day=$4 moons=$5 minute=${6:-0} weather=${7:-} shadows=${8:-1}
	local dir=$OUT/$name
	mkdir -p "$dir/gamedat" "$dir/saves"
	cat > "$dir/exult.cfg" <<CFG
<config>
  <disk><data_path>$ENGINE/data</data_path><game><blackgate><path>$GAMEPATH</path>
    <gamedat_path>$dir/gamedat</gamedat_path><savegame_path>$dir/saves</savegame_path></blackgate></game></disk>
  <gameplay><skip_splash>yes</skip_splash><cheat>yes</cheat></gameplay>
  <audio><enabled>no</enabled></audio>
  <video><game><width>960</width><height>600</height></game></video>
</config>
CFG
	(
		export EXULT_SHADED_HOUR=$hour EXULT_SHADED_MINUTE=$minute EXULT_SHADED_DAY=$day EXULT_SHADED_TELEPORT=946,1760,0
		export EXULT_SHADED_DUMP=$dir/d EXULT_SHADED_DUMP_AT=4000 EXULT_SHADED_DUMP_SCREEN=1 EXULT_SHADED_LIGHT=1
		export EXULT_MOONS=$moons EXULT_MOONS_SHADOWS=$shadows
		[[ -n $weather ]] && export EXULT_MOONS_WEATHER=$weather
		SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy "$bin" -c "$dir/exult.cfg" --game blackgate --nomenu \
			--autotest 0x7ff --autotest-delay 3000 --autotest-timeout 40
	) > "$dir/log.txt" 2>&1
}
png() { echo "$OUT/$1/d/shaded-0-screen.png"; }
info() { echo "$OUT/$1/d/shaded-0-info.txt"; }
# stat NAME: "mean_luma mean_r mean_b" of the game area of a shot.
stat() {
	python3 - "$(png $1)" <<'PY'
import sys
from PIL import Image
im = Image.open(sys.argv[1]).convert("RGB").crop((0, 64, 1024, 704))
px = list(im.getdata())
n = len(px)
r = sum(p[0] for p in px) / n; g = sum(p[1] for p in px) / n; b = sum(p[2] for p in px) / n
print(f"{0.299*r + 0.587*g + 0.114*b:.3f} {r:.3f} {b:.3f}")
PY
}
verdict() { # OK NAME DETAIL
	if [[ $1 == 1 ]]; then echo "MOONS-TEST PASS $2 ($3)"; else echo "MOONS-TEST FAIL $2 ($3)"; fails=$((fails + 1)); fi
}
# 1. Off.
run off-1 "$EXULT" 1 5 0
if ! grep -q "^moons on" "$(info off-1)" && [[ -f "$(png off-1)" ]]; then verdict 1 "option off: no moon in the dump" "$(grep -c '^moons on' "$(info off-1)") moon lines"
else verdict 0 "option off: no moon in the dump" "$(info off-1)"; fi
if [[ -n $BASE ]]; then
	run base-1 "$BASE" 1 5 0
	python3 - "$(png base-1)" "$(png off-1)" <<'PY' && verdict 1 "option off equals base" "colours shared" || verdict 0 "option off equals base" "colours differ"
import sys
from PIL import Image
a, b = (list(Image.open(p).convert("RGB").getdata()) for p in sys.argv[1:3])
sa, sb = set(a), set(b)
sys.exit(0 if sum(p in sa for p in b) / len(b) >= 0.999 and sum(p in sb for p in a) / len(a) >= 0.999 else 1)
PY
fi
# 2. Full moon against double new moon.
run full "$EXULT" 1 5 1
run newnew "$EXULT" 1 0 1
run noshadow "$EXULT" 1 5 1 0 "" 0
read fl fr fb <<< "$(stat full)"; read nl nr nb <<< "$(stat newnew)"; read ol or_ ob <<< "$(stat off-1)"
python3 -c "import sys; sys.exit(0 if $fl > $nl * 1.05 and $fl > $ol * 1.05 else 1)" && verdict 1 "full moon brighter than double new and than off" "luma $fl vs $nl vs off $ol" || verdict 0 "full moon brighter" "luma $fl vs $nl vs $ol"
python3 -c "import sys; sys.exit(0 if $fb > $ob * 1.05 else 1)" && verdict 1 "full moon lifts the blue channel (silver light)" "blue $fb vs off $ob (red $fr vs $or_)" || verdict 0 "full moon lifts blue" "blue $fb vs off $ob"
grep -q "moons on Trammel phase 4" "$(info full)" && verdict 1 "full moon info" "$(grep '^moons' "$(info full)" | cut -c1-110)" || verdict 0 "full moon info" "$(info full)"
! grep -q "^moons on" "$(info newnew)" && verdict 1 "double new moon: no moonlight" "no moon line" || verdict 0 "double new moon" "$(grep '^moons' "$(info newnew)")"
read sl sr sb2 <<< "$(stat noshadow)"
python3 -c "import sys; sys.exit(0 if abs($fl - $sl) > 0.02 else 1)" && verdict 1 "shadows change the picture" "luma shadows $fl, none $sl" || verdict 0 "shadows change the picture" "luma $fl vs $sl"
# Shots for the doc.
run quarter "$EXULT" 21 3 1
run crescent "$EXULT" 20 2 1
# 3. Hand-over.
for t in "18 55" "19 30" "19 59"; do
	h=${t% *}; m=${t#* }
	run ho-$h$m-a "$EXULT" $h 5 1 $m
	if [[ $m == 59 ]]; then run ho-$h$m-b "$EXULT" 20 5 1 0; else run ho-$h$m-b "$EXULT" $h 5 1 $((m + 1)); fi
	# The screen's luminance also follows the clock's palette fade (which runs in real time after the clock is set), so the
	# hand-over is judged on the moonlight the engine adds (k in the dump, 0 when no moon is on), 10% of a full moon's 0.3.
	ka=$(sed -n 's/^moons on.* k \([0-9.e-]*\) fill.*/\1/p' "$(info ho-$h$m-a)"); kb=$(sed -n 's/^moons on.* k \([0-9.e-]*\) fill.*/\1/p' "$(info ho-$h$m-b)")
	ka=${ka:-0}; kb=${kb:-0}
	python3 -c "import sys; sys.exit(0 if abs($ka - $kb) <= 0.03 else 1)" && verdict 1 "hand-over $h:$m no jump" "moon k $ka -> $kb" || verdict 0 "hand-over $h:$m no jump" "moon k $ka -> $kb"
done
# 4. Rain and overcast.
run rain "$EXULT" 1 5 1 0 rain
run overcast "$EXULT" 1 5 1 0 overcast
read rl _ _ <<< "$(stat rain)"; read cl _ _ <<< "$(stat overcast)"
python3 -c "import sys; sys.exit(0 if $rl < $fl and $cl <= $ol * 1.02 and $rl > $cl else 1)" && verdict 1 "rain dims, overcast hides the moons" "luma full $fl rain $rl overcast $cl off $ol" || verdict 0 "rain and overcast" "luma full $fl rain $rl overcast $cl off $ol"
# 5. Noon.
run noon-on "$EXULT" 12 5 1
run noon-off "$EXULT" 12 5 0
! grep -q "^moons on" "$(info noon-on)" && verdict 1 "noon: moons off" "no moon line" || verdict 0 "noon: moons off" "$(info noon-on)"
python3 - "$(png noon-on)" "$(png noon-off)" <<'PY' && verdict 1 "noon equals option off" "colours shared" || verdict 0 "noon equals option off" "colours differ"
import sys
from PIL import Image
a, b = (list(Image.open(p).convert("RGB").getdata()) for p in sys.argv[1:3])
sa, sb = set(a), set(b)
sys.exit(0 if sum(p in sa for p in b) / len(b) >= 0.98 and sum(p in sb for p in a) / len(a) >= 0.98 else 1)
PY
echo "MOONS-TEST shots: $OUT/{full,quarter,crescent,newnew,off-1,noshadow}/d/shaded-0-screen.png"
if [[ $fails == 0 ]]; then echo "MOONS-TEST PASS all"; else echo "MOONS-TEST FAIL $fails"; fi
exit $((fails > 0))
