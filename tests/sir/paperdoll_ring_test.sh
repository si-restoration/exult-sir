#!/bin/sh
# Extra ring slots keep the save file stock (feature/paperdolls). Needs Serpent Isle, like
# tools/mui/tests/run.sh. Never installs, never touches the user's saves or config.
#   tests/sir/paperdoll_ring_test.sh [STOCK_TREE]
# 1. Runs tools/mui/tests/paperdoll-rings.mui with this worktree's build (EXULT_BIN to change): the
#    model, the sidecar and the round trips, including an old save and ring_slots=2.
# 2. Loads the saves it made with a built tree WITHOUT the feature, its own binary and data
#    (STOCK_TREE, default the sir-batch6 worktree, the base of this branch), and counts every item of
#    the Avatar.
# 3. Compares the stock save files of a save made with rings worn in extra slots and one made with the
#    same game state and no tags: npc.dat and every ireg must be byte for byte the same.
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
ENGINE=$(cd "$HERE/../.." && pwd)
RUN=${RUN:-${TMPDIR:-/tmp}/paperdoll-ring-run}
STOCK=${1:-$ENGINE/../sir-batch6}
export RUN
rm -rf "$RUN/saves"
EXULT_BIN=${EXULT_BIN:-$ENGINE/exult} "$ENGINE/tools/mui/tests/run.sh" "$ENGINE/tools/mui/tests/paperdoll-rings.mui"
cp "$HERE/paperdoll-stock-load.mui.in" "$RUN/paperdoll-stock-load.mui"
EXULT_BIN="$STOCK/exult" "$STOCK/tools/mui/tests/run.sh" "$RUN/paperdoll-stock-load.mui"
# 3: the saves 1 (tags, sidecar) and 2 (the same, written again). Save 4 has no tags: compare 1 with 4's
# stock files after loading nothing: both come from the same pack, so npc.dat and iregs must match.
python3 "$HERE/paperdoll_compare_saves.py" "$RUN/saves"
