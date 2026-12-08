#!/bin/sh
# Stock-unchanged proof and dump run for the environment foundation (docs/environment.md), headless and in the
# foreground. Runs environment.mui three times with the build-tree engine and compares the pictures (see the end for the tolerance):
#   nodata   option off, no environment.txt (mod "uic"); nodata2 repeats it as the noise control
#   off      option off, environment.txt present (mod "uicq")
#   on       option on, environment.txt present, dumps written to $RUN/dumps
# Refuses to run unless SDL_VIDEO_DRIVER is dummy and EXULT_BIN (default ./exult of this worktree) is a build-tree path.
#   SDL_VIDEO_DRIVER=dummy environment-run.sh        (RUN default /tmp/env-foundation-run/proof)
# Exit 1 if any picture differs or a script fails.
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
ENGINE=$(cd "$HERE/../../.." && pwd)
BIN=${EXULT_BIN:-$ENGINE/exult}
[ "$SDL_VIDEO_DRIVER" = dummy ] || { echo "environment-run.sh: set SDL_VIDEO_DRIVER=dummy (headless only)"; exit 2; }
case "$BIN" in
/opt/homebrew/* | */tools/bin/* | /Applications/* | /usr/*) echo "environment-run.sh: $BIN is not a build-tree binary"; exit 2 ;;
esac
[ -x "$BIN" ] || { echo "environment-run.sh: no binary $BIN"; exit 2; }
if pgrep -f 'tools/bin/exult-preview/bin/exult' > /dev/null; then echo "environment-run.sh: the preview game is running; not starting"; exit 3; fi
TOP=${RUN:-/tmp/env-foundation-run/proof}
rm -rf "$TOP/nodata" "$TOP/nodata2" "$TOP/off" "$TOP/on" "$TOP/checks"
mkdir -p "$TOP/dumps"
# the same script for the "uic" mod: no environment.txt there
grep -v '^# mod: uicq' "$HERE/environment.mui" > "$TOP/environment-nodata.mui"
cat > "$TOP/video-on.xml" <<X
  <video>
    <environment>
      <enabled>yes</enabled>
      <dump_dir>$TOP/dumps</dump_dir>
    </environment>
  </video>
X
: > "$TOP/video-none.xml"
rc=0
run() {	# label expect script videofile
	mkdir -p "$TOP/$1"
	ENV_LABEL=$1 ENV_EXPECT=$2 RUN="$TOP/$1" EXULT_BIN="$BIN" EXULT_TEST_VIDEO="$4" sh "$HERE/run.sh" "$3" > "$TOP/$1/out.txt" 2>&1 || rc=1
	grep 'MUI-TEST \(FAIL\|DONE\)\|EXIT' "$TOP/$1/out.txt" || true
	grep 'MUI-TEST info env' "$TOP/$1/log.txt" || true
	grep -q 'DONE [0-9]* pass 0 fail' "$TOP/$1/last.txt" || rc=1
}
run nodata off "$TOP/environment-nodata.mui" "$TOP/video-none.xml"
run nodata2 off "$TOP/environment-nodata.mui" "$TOP/video-none.xml"
run off off "$HERE/environment.mui" "$TOP/video-none.xml"
run on on "$HERE/environment.mui" "$TOP/video-on.xml"
run checks on "$HERE/environment-checks.mui" "$TOP/video-on.xml"
# Water shimmer (palette cycling) and sparkles run on real time, so two stock runs differ by a few hundred pixels.
# A run passes when it differs from the first stock run by no more than 0.25% of the pixels; the second stock run
# (the control) shows the noise level of the day. A drawn overlay would differ by far more.
python3 - "$TOP" <<'PY' || rc=1
import sys
from PIL import Image, ImageChops
top = sys.argv[1]
bad = 0
for place in "monitor fawn moonshade cave open".split():
    base = Image.open(f"{top}/nodata/shots/after/env-nodata-{place}.png").convert("RGB")
    limit = base.size[0] * base.size[1] * 25 // 10000
    line = [place]
    for label in ("nodata2", "off", "on"):
        img = Image.open(f"{top}/{label}/shots/after/env-{label}-{place}.png").convert("RGB")
        n = sum(1 for px in ImageChops.difference(base, img).getdata() if px != (0, 0, 0))
        line.append(f"{label}={n}")
        if label != "nodata2" and n > limit:
            bad = 1
            line.append("TOO MANY")
    print("pixels differing from stock run 1:", " ".join(line), f"(limit {limit})")
sys.exit(bad)
PY
exit $rc
