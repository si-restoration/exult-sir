#!/bin/sh
# Run book-shots.mui headless, in the foreground, on a throwaway mod and config, for each style and
# size at 80% window opacity with the run-time TrueType path on: a short book, a long book paged, a
# scroll and a Serpentine (rune font) book, in Classic (original gumps), Enhanced and Modern. Needs Serpent Isle; its path is read from
# the user's exult.cfg (read only). Never installs and never touches the user's saves.
#   book-shots-run.sh OUTDIR [STYLE...]    (STYLE: classic ultima modern; default all three)
# Environment:
#   EXULT_BIN   engine binary (default ./exult of the build dir in BUILD)
#   BUILD       build folder (default: the folder with exult and data/exult.flx)
#   SIZES       "960x600 1280x800" (default)
#   FONTSET     value for config/gameplay/fonts (default: unset, i.e. original)
#   MENU_SCALE  value for config/gameplay/menu_scale in percent (default: unset, i.e. 100)
#   TTF_PATCH   folder copied into the throwaway mod's patch folder (e.g. fonts/ui_sans.ttf)
#   (the scratch folder is a fresh mktemp dir; an inherited RUN is ignored)
#   EXULT_USER_CFG  config to read the game path from
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
OUT=${1:?output folder}
TTF=yes
LANGUAGE=
shift $(( $# < 1 ? $# : 1 ))
STYLES=${*:-"classic ultima modern"}
BIN=${EXULT_BIN:?set EXULT_BIN}
BUILD=${BUILD:-$(dirname "$BIN")}
SIZES=${SIZES:-"1280x800 1720x720"}
RUN=$(mktemp -d "${TMPDIR:-/tmp}/book-shots.XXXXXX")
CFG=${EXULT_USER_CFG:-$HOME/Library/Preferences/exult.cfg}
GAMEPATH=$(sed -n '/<silverseed>/,/<\/silverseed>/s:.*<path>\(.*\)</path>.*:\1:p' "$CFG" | head -1)
mkdir -p "$OUT" "$RUN/mods/bks/data" "$RUN/gamedat" "$RUN/saves"
[ -n "$TTF_PATCH" ] && cp -R "$TTF_PATCH"/. "$RUN/mods/bks/data/"
cat > "$RUN/mods/bks.cfg" <<MOD
<mod_info>
 <display_string>
BOOK SHOTS
 </display_string>
 <required_version>
  1.7.0git
 </required_version>
 <patch>
 __MOD_PATH__/data
 </patch>
 <gamedat_path>
 $RUN/gamedat
 </gamedat_path>
 <savegame_path>
 $RUN/saves
 </savegame_path>
</mod_info>
MOD
LANGLINE=""
[ -n "$LANGUAGE" ] && LANGLINE="<language>$LANGUAGE</language>"
FONTLINE=""
[ -n "$FONTSET" ] && FONTLINE="<fonts>$FONTSET</fonts>"
SCALELINE=""
[ -n "$MENU_SCALE" ] && SCALELINE="<menu_scale>$MENU_SCALE</menu_scale>"
cat > "$RUN/exult.cfg" <<CONF
<config>
  <disk>
    <data_path>$BUILD/data</data_path>
    <game>
      <silverseed>
        <path>$GAMEPATH</path>
        <mods>$RUN/mods</mods>
      </silverseed>
    </game>
  </disk>
  <gameplay>
    <skip_splash>yes</skip_splash>
    <cheat>yes</cheat>
    $LANGLINE
    $FONTLINE
    $SCALELINE
  </gameplay>
  <audio>
    <enabled>no</enabled>
  </audio>
  <video>
    <ttf>
      <enabled>$TTF</enabled>
    </ttf>
  </video>
</config>
CONF
FAILED=0
for STYLE in $STYLES; do
	for SIZE in $SIZES; do
		W=${SIZE%x*}
		H=${SIZE#*x}
		TAG=$STYLE-$SIZE
		cp "$RUN/exult.cfg" "$RUN/exult.run.cfg"
		echo "== $TAG"
		THEMED=yes
		TURN="key space"
		[ "$STYLE" = classic ] && THEMED=no && TURN="game-click 160 100"
		export STYLE W H TAG THEMED TURN SHOTS=$OUT
		SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy EXULT_MUI_TEST="$HERE/book-shots.mui" EXULT_MUI_TEST_TIMEOUT=${EXULT_MUI_TEST_TIMEOUT:-150} \
			"$BIN" -c "$RUN/exult.run.cfg" --game silverseed --mod bks --nomenu > "$RUN/log-$TAG.txt" 2>&1 < /dev/null || true
		grep -E "MUI-TEST (FAIL|DONE)" "$RUN/log-$TAG.txt" | tail -3
		grep -q "DONE [0-9]* pass 0 fail" "$RUN/log-$TAG.txt" || FAILED=1
		cp "$RUN/log-$TAG.txt" "$OUT/log-$TAG.txt"
	done
done
rm -rf "$RUN"
exit $FAILED
