#!/bin/sh
# Run smooth-walk.mui and smooth-zoom.mui headless (SDL dummy video, no window) with the glide log on,
# then check the log (smooth-check.py).
#   tools/mui/tests/smooth-run.sh        (RUN folder: $RUN or /tmp/smooth-run/mui)
# Needs Serpent Isle (path read from the user's exult.cfg, read only). Never touches saves or tools/bin.
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
RUN=${RUN:-/tmp/smooth-run/mui}
mkdir -p "$RUN"
rm -f "$RUN/glide.log"
RUN=$RUN EXULT_GLIDE_LOG="$RUN/glide.log" sh "$HERE/run.sh" "$HERE/smooth-walk.mui"
python3 "$HERE/smooth-check.py" "$RUN/glide.log"
RUN=$RUN sh "$HERE/run.sh" "$HERE/smooth-zoom.mui"
