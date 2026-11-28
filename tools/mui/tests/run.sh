#!/bin/sh
# Run headless Mui_selftest scripts against a throwaway mod, foreground, one
# process per script. Needs Serpent Isle; its path is read from the user's
# exult.cfg (read only). Never installs and never writes to the user's saves.
#   tools/mui/tests/run.sh [script.mui ...]     (default: every *.mui here)
# Environment:
#   RUN    scratch folder (default $TMPDIR/ui-consistency-run)
#   SHOTS  folder for screenshots (default $RUN/shots), exported to scripts
#   EXULT_BIN  engine binary (default ./exult of this worktree)
#   EXULT_USER_CFG  config to read the game path from
# Prints the MUI-TEST lines; each script must end "MUI-TEST DONE n pass 0 fail".
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
ENGINE=$(cd "$HERE/../../.." && pwd)
BIN=${EXULT_BIN:-$ENGINE/exult}
RUN=${RUN:-${TMPDIR:-/tmp}/ui-consistency-run}
SHOTS=${SHOTS:-$RUN/shots}
CFG=${EXULT_USER_CFG:-$HOME/Library/Preferences/exult.cfg}
GAMEPATH=$(sed -n '/<silverseed>/,/<\/silverseed>/s:.*<path>\(.*\)</path>.*:\1:p' "$CFG" | head -1)
mkdir -p "$RUN/mods/uic/data" "$RUN/gamedat" "$RUN/saves" "$SHOTS"
cat > "$RUN/mods/uic.cfg" <<MOD
<mod_info>
 <display_string>
UI CONSISTENCY TEST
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
cat > "$RUN/exult.cfg" <<CONF
<config>
  <disk>
    <data_path>$ENGINE/data</data_path>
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
  </gameplay>
  <audio>
    <enabled>no</enabled>
  </audio>
</config>
CONF
[ $# -gt 0 ] || set -- "$HERE"/*.mui
FAILED=0
for script in "$@"; do
	cp "$RUN/exult.cfg" "$RUN/exult.run.cfg"
	echo "== $script"
	SHOTS=$SHOTS SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy \
		EXULT_MUI_TEST="$script" EXULT_MUI_TEST_TIMEOUT=${EXULT_MUI_TEST_TIMEOUT:-120} \
		"$BIN" -c "$RUN/exult.run.cfg" --game silverseed --mod uic --nomenu > "$RUN/log.txt" 2>&1 || true
	grep -E "MUI-TEST (PASS|FAIL|DONE)" "$RUN/log.txt" | tee "$RUN/last.txt" | grep -E "FAIL|DONE" || true
	grep -q "DONE [0-9]* pass 0 fail" "$RUN/last.txt" || FAILED=1
done
exit $FAILED
