#!/bin/sh
# Stock-unchanged proof and effect run for the roof map weather option (docs/roof_map.md), headless and in the
# foreground. Runs roof-weather.mui four times with the build-tree engine and compares the clear-weather pictures:
#   nodata   option off, no environment.txt (mod "uic"); nodata2 repeats it as the noise control
#   off      option off, environment.txt present (mod "uicq")
#   on       config/video/roof_map/weather yes (the roof map starts with it), dumps to $TOP/dumps
# The counters of the off runs stay 0 (nothing is tested); the on run hides some drops and shows others.
# Refuses to run unless SDL_VIDEO_DRIVER is dummy and EXULT_BIN (default ./exult of this worktree) is a build-tree path.
#   SDL_VIDEO_DRIVER=dummy roof-weather-run.sh        (TOP default /tmp/relit-session-a-run/roof-weather)
# Exit 1 if any picture differs or a script fails.
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
ENGINE=$(cd "$HERE/../../.." && pwd)
BIN=${EXULT_BIN:-$ENGINE/exult}
[ "$SDL_VIDEO_DRIVER" = dummy ] || { echo "roof-weather-run.sh: set SDL_VIDEO_DRIVER=dummy (headless only)"; exit 2; }
case "$BIN" in
/opt/homebrew/* | */tools/bin/* | /Applications/* | /usr/*) echo "roof-weather-run.sh: $BIN is not a build-tree binary"; exit 2 ;;
esac
[ -x "$BIN" ] || { echo "roof-weather-run.sh: no binary $BIN"; exit 2; }
if pgrep -f 'tools/bin/exult-preview/bin/exult' > /dev/null; then echo "roof-weather-run.sh: the preview game is running; not starting"; exit 3; fi
TOP=${TOP:-/tmp/relit-session-a-run/roof-weather}
rm -rf "$TOP/nodata" "$TOP/nodata2" "$TOP/off" "$TOP/on"
mkdir -p "$TOP/dumps"
# the same script for the "uic" mod: no environment.txt there
grep -v '^# mod: uicq' "$HERE/roof-weather.mui" > "$TOP/roof-weather-nodata.mui"
cat > "$TOP/video-on.xml" <<X
  <video>
    <roof_map>
      <weather>yes</weather>
    </roof_map>
    <environment>
      <dump_dir>$TOP/dumps</dump_dir>
    </environment>
  </video>
X
: > "$TOP/video-none.xml"
rc=0
run() {	# label expect count count2 script videofile
	mkdir -p "$TOP/$1"
	RW_LABEL=$1 RW_EXPECT=$2 RW_COUNT=$3 RW_COUNT2=$4 RUN="$TOP/$1" EXULT_BIN="$BIN" EXULT_TEST_VIDEO="$6" sh "$HERE/run.sh" "$5" > "$TOP/$1/out.txt" 2>&1 || rc=1
	grep 'MUI-TEST \(FAIL\|DONE\)\|EXIT' "$TOP/$1/out.txt" || true
	grep 'MUI-TEST info env' "$TOP/$1/log.txt" || true
	grep -q 'DONE [0-9]* pass 0 fail' "$TOP/$1/last.txt" || rc=1
}
run nodata off tested=0 builds=0 "$TOP/roof-weather-nodata.mui" "$TOP/video-none.xml"
run nodata2 off tested=0 builds=0 "$TOP/roof-weather-nodata.mui" "$TOP/video-none.xml"
run off off tested=0 builds=0 "$HERE/roof-weather.mui" "$TOP/video-none.xml"
run on on hidden\>0 shown\>0 "$HERE/roof-weather.mui" "$TOP/video-on.xml"
# The clear-weather pictures: the option must not change the world. Water shimmer and sparkles run on real time, so two
# stock runs differ by a few hundred pixels; a run passes when it differs from the first stock run by no more than 0.25%
# of the pixels (the second stock run is the noise control).
python3 - "$TOP" <<'PY' || rc=1
import sys
from PIL import Image, ImageChops
top = sys.argv[1]
base = Image.open(f"{top}/nodata/shots/after/roof-nodata-clear.png").convert("RGB")
limit = base.size[0] * base.size[1] * 25 // 10000
bad = 0
line = ["clear"]
for label in ("nodata2", "off", "on"):
    img = Image.open(f"{top}/{label}/shots/after/roof-{label}-clear.png").convert("RGB")
    n = sum(1 for px in ImageChops.difference(base, img).getdata() if px != (0, 0, 0))
    line.append(f"{label}={n}")
    if label != "nodata2" and n > limit:
        bad = 1
        line.append("TOO MANY")
print("pixels differing from stock run 1:", " ".join(line), f"(limit {limit})")
sys.exit(bad)
PY
exit $rc
