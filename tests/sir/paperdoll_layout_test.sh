#!/bin/sh
# A <PATCH>/gump_info.txt overrides the bundled paperdoll_slot, paperdoll_stats and
# paperdoll_ring_blocked rows (feature/paperdolls). Needs Serpent Isle, like tools/mui/tests/run.sh.
#   tests/sir/paperdoll_layout_test.sh
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
ENGINE=$(cd "$HERE/../.." && pwd)
RUN=${RUN:-${TMPDIR:-/tmp}/paperdoll-layout-run}
export RUN
mkdir -p "$RUN/mods/uic/data"
cat > "$RUN/mods/uic/data/gump_info.txt" <<'PATCH'
%%section version
:1
%%endsection
%%section paperdoll_slot
:3/4/6/6
:5/9/1/1
:5/-1/1/1
:6/0/55/66
%%endsection
%%section paperdoll_stats
:0/2
:1/0
:2/0
:3/9
%%endsection
%%section paperdoll_ring_blocked
:887/0
%%endsection
PATCH
cp "$HERE/paperdoll-layout-patch.mui.in" "$RUN/paperdoll-layout-patch.mui"
# run.sh rewrites the mod folder's cfg but keeps the patch folder.
EXULT_BIN=${EXULT_BIN:-$ENGINE/exult} "$ENGINE/tools/mui/tests/run.sh" "$RUN/paperdoll-layout-patch.mui"
rm -f "$RUN/mods/uic/data/gump_info.txt"
