#!/bin/sh
# Classic paperdolls are pixel-identical with the option off (feature/paperdolls). Needs Serpent Isle, like
# tools/mui/tests/run.sh. Never installs, never touches the user's saves or config.
#   tests/sir/paperdoll_classic_test.sh [BASE_TREE]
# Dumps the stock paperdoll of ten characters (the Avatar, party members, one with a two-handed weapon) in
# the Classic, Enhanced and Modern menu styles with config/gameplay/paperdoll/style = classic, and in Classic
# with it = themed, with this worktree's build and with a built tree WITHOUT the feature (BASE_TREE, default
# the sir-batch6 worktree), then compares the gump layers with tools/mui/tests/classic-compare.py.
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
ENGINE=$(cd "$HERE/../.." && pwd)
BASE=${1:-$ENGINE/../sir-batch6}
OUT=${OUT:-${TMPDIR:-/tmp}/paperdoll-classic-run}
rm -rf "$OUT"
mkdir -p "$OUT/base" "$OUT/new"
cp "$HERE/paperdoll-classic.mui.in" "$OUT/paperdoll-classic.mui"
for SIDE in base new; do
	if [ $SIDE = base ]; then TREE=$BASE; else TREE=$ENGINE; fi
	mkdir -p "$OUT/$SIDE/shots/classic"
	RUN="$OUT/$SIDE/run" SHOTS="$OUT/$SIDE/shots" EXULT_BIN="$TREE/exult" "$TREE/tools/mui/tests/run.sh" "$OUT/paperdoll-classic.mui"
	mv "$OUT/$SIDE/shots/classic/"*.pgm "$OUT/$SIDE/"
done
python3 "$ENGINE/tools/mui/tests/classic-compare.py" "$OUT/base" "$OUT/new" "$OUT/report.md"
