#!/bin/sh
# Stock-unchanged proof of feature/world-map: worldmap-stock.mui saves a game with the world map off, as a zip
# (slot 3) and as a flex (slot 4), with the base build twice and with this build once (its uicq mod also holds
# quest_places.txt). The saves are compared entry by entry: the names and number of entries must match the
# base, there must be no worldmap.dat entry, and every entry the two base runs agree on must be byte-identical
# in this build (the save info, screenshot and world state carry times that vary from run to run, so those are
# listed and not compared; the zip's own timestamps are not compared either). Headless, foreground.
#   tools/mui/tests/worldmap-stock.sh BASE_WORKTREE    (the base worktree holds its own built ./exult)
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
ENGINE=$(cd "$HERE/../../.." && pwd)
BASE=$(cd "${1:?base worktree}" && pwd)
OUT=${OUT:-${TMPDIR:-/tmp}/worldmap-stock}
rm -rf "$OUT"
for who in base mine base2; do
	case $who in base*) E=$BASE ;; *) E=$ENGINE ;; esac
	RUN=$OUT/run-$who SHOTS=$OUT/shots-$who EXULT_BIN=$E/exult sh "$E/tools/mui/tests/run.sh" "$HERE/worldmap-stock.mui"
done
python3 "$HERE/worldmap-stock-compare.py" "$OUT"
