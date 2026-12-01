#!/bin/sh
# Run quests/mui/quest_journal.mui headless against a throwaway mod that holds
# quests/mui/quests.txt and patchkeys.txt in its patch folder. Needs Serpent
# Isle; its path is read from the user's exult.cfg (read only).
#   quests/mui/run.sh [RUNDIR] [SHOTDIR]
# Prints the MUI-TEST lines; "MUI-TEST DONE n pass 0 fail" means success.
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
ENGINE=$(cd "$HERE/../.." && pwd)
RUN=${1:-${TMPDIR:-/tmp}/quest-journal-run}
SHOTS=${2:-$RUN/shots}
CFG=${EXULT_USER_CFG:-$HOME/Library/Preferences/exult.cfg}
GAMEPATH=$(sed -n '/<silverseed>/,/<\/silverseed>/s:.*<path>\(.*\)</path>.*:\1:p' "$CFG" | head -1)
mkdir -p "$RUN/mods/qj/data" "$RUN/gamedat" "$RUN/saves" "$SHOTS"
cp "$HERE/quests.txt" "$HERE/quest_hints.txt" "$HERE/patchkeys.txt" "$RUN/mods/qj/data/"
cat > "$RUN/mods/qj.cfg" <<MOD
<mod_info>
 <display_string>
QJ TEST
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
QJ_SHOT_DIR=$SHOTS SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy \
	EXULT_MUI_TEST="$HERE/quest_journal.mui" EXULT_MUI_TEST_TIMEOUT=${EXULT_MUI_TEST_TIMEOUT:-120} \
	"$ENGINE/exult" -c "$RUN/exult.cfg" --game silverseed --mod qj --nomenu > "$RUN/log.txt" 2>&1 || true
grep -E "MUI-TEST (PASS|FAIL|DONE)" "$RUN/log.txt"
