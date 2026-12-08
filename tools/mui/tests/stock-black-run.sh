#!/bin/sh
# Render the stock-black.mui views with a base engine build and with this one, headless and in the foreground, and
# compare the pictures byte for byte.
#   stock-black-run.sh BASE_BUILD_DIR      (a built worktree that still has the void fill, run without its data)
# Each build runs with its own run.sh, binary and data folder. Run folders: $RUN/base and $RUN/new (default
# /tmp/stock-black-run). Exit 1 if any picture differs.
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
BASE=$(cd "${1:?base build dir}" && pwd)
TOP=${RUN:-/tmp/stock-black-run}
for w in base new; do
	runsh=$HERE/run.sh
	[ "$w" = base ] && runsh=$BASE/tools/mui/tests/run.sh
	mkdir -p "$TOP/$w"
	RUN="$TOP/$w" EXULT_BIN= sh "$runsh" "$HERE/stock-black.mui" | grep 'MUI-TEST DONE\|EXIT\|FAIL' || true
done
rc=0
for f in "$TOP"/base/shots/after/stock-black-*.png; do
	n=$(basename "$f")
	if cmp -s "$f" "$TOP/new/shots/after/$n"; then echo "same $n"; else echo "DIFFERENT $n"; rc=1; fi
done
exit $rc
