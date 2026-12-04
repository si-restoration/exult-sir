#!/bin/sh
# Run the void fill scripts (voidfill.mui, voidfill-nodata.mui) headless, in the foreground, through run.sh,
# with a 1720x720 game area at scale 1 so the black east mountains are in view (docs/void_fill.md).
# Environment as run.sh (RUN, SHOTS, EXULT_BIN, EXULT_USER_CFG); EXULT_TEST_VIDEO is set here.
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
EXULT_TEST_VIDEO="$HERE/voidfill/video.xml" exec sh "$HERE/run.sh" "$HERE/voidfill.mui" "$HERE/voidfill-nodata.mui"
