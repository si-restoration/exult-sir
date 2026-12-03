#!/bin/sh
# Classic A/B proof for readable books: the same book and scroll, opened and paged by real usecode
# (ab.uc, ab.mui), on the base binary and on the branch binary, compared pixel by pixel.
# Headless, in the foreground, through tools/test/run-headless.sh (throwaway config, gamedat and saves).
#   books-ab/run.sh BASE_EXULT BRANCH_EXULT OUTDIR
# Cases: Classic style with books/style=themed, Classic style with books/style=classic, Enhanced style
# with books/style=classic. Each frame is compared whole (cmp) and, where the world shows around the
# gump, inside the gump (png_diff.py with the gump's rectangle at 1280x800): the water and the rabbit
# behind the gump animate, so whole frames of two runs differ outside the gump even for one binary
# (the base is run twice in the first case to show it). Needs SIR_ROOT and Serpent Isle.
set -u
BASE=${1:?base exult}
NEW=${2:?branch exult}
OUT=${3:?output folder}
HERE=$(cd "$(dirname "$0")" && pwd)
: "${SIR_ROOT:?set SIR_ROOT}"
BOOK_RECT=262,186,1100,616
SCROLL_RECT=430,156,905,640
FAIL=0
run() {    # run BINARY DIR STYLE OPTION
	mkdir -p "$2"
	AB_STYLE=$3 AB_OPTION=$4 W=1280 H=800 SHOTS=$2 EXULT_MUI_TEST=$HERE/ab.mui EXULT_MUI_TEST_TIMEOUT=150 \
		"$SIR_ROOT/tools/test/run-headless.sh" -e "$1" -u "$HERE/ab.uc" -d 3000 -t 45 0x1FD3 > "$2/log.txt" 2>&1
	grep -E "MUI-TEST (FAIL|DONE)" "$2/log.txt" | tail -2
	grep -q "MUI-TEST DONE [0-9]* pass 0 fail" "$2/log.txt" || { echo "SCRIPT FAILED $2"; FAIL=1; }
}
compare() {    # compare DIR_A DIR_B LABEL
	for N in book-1 book-2 book-3 next-1 scroll-1 scroll-2 next-2 after; do
		A=$1/$N.png
		B=$2/$N.png
		[ -f "$A" ] && [ -f "$B" ] || { echo "MISSING $3 $N"; FAIL=1; continue; }
		if cmp -s "$A" "$B"; then
			echo "SAME        $3 $N (whole frame)"
			continue
		fi
		case $N in
			book-* | next-1) R=$BOOK_RECT ;;
			scroll-*) R=$SCROLL_RECT ;;
			*) R= ;;
		esac
		if [ -z "$R" ]; then
			echo "WORLD ONLY  $3 $N (no gump open; $(python3 "$HERE/png_diff.py" "$A" "$B"))"
		elif G=$(python3 "$HERE/png_diff.py" "$A" "$B" "$R"); then
			echo "SAME        $3 $N (inside the gump $R; world outside: $(python3 "$HERE/png_diff.py" "$A" "$B"))"
		else
			echo "DIFFER      $3 $N inside the gump: $G"
			FAIL=1
		fi
	done
}
for CASE in "classic themed" "classic classic" "ultima classic"; do
	set -- $CASE
	C=$OUT/$1-$2
	run "$BASE" "$C/base" "$1" "$2"
	run "$NEW" "$C/branch" "$1" "$2"
	# The original gump must turn its pages, or the comparison proves little.
	for P in "book-1 book-2" "book-2 book-3" "scroll-1 scroll-2" "next-1 next-2"; do
		set -- $P
		if cmp -s "$C/branch/$1.png" "$C/branch/$2.png"; then
			echo "NO TURN     $C $1 $2"
			FAIL=1
		fi
	done
	compare "$C/base" "$C/branch" "$(basename "$C")"
	if [ "$CASE" = "classic themed" ]; then
		run "$BASE" "$C/base2" classic themed
		compare "$C/base" "$C/base2" "$(basename "$C") base-vs-base"
	fi
done
[ $FAIL = 0 ] && echo "BOOKS-AB: PASS" || echo "BOOKS-AB: FAIL"
exit $FAIL
