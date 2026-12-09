#!/bin/sh
# Headless audio measurements for music crossfades and positional sound (docs/audio_mix.md), in the foreground.
# The engine runs with SDL's dummy video driver and its disk audio driver, which writes the mixed output to a file; the
# files are measured by audiomix/audiomix-measure.py. Three runs of each script:
#   nodata  both options off, no music_states.txt or positional_sound.txt (stock Exult)
#   off     both options off, both data files present (the files are not read)
#   on      both options on, both data files present
# The tones are loose files (music/101.ogg, 102, 103; sfx/900.wav, 906.wav) in the throwaway mod, present in every run.
# Refuses to run unless EXULT_BIN (default ./exult of this worktree) is a build-tree path, or while the preview game runs.
# Never touches tools/bin, a user exult.cfg (read only, for the game path) or saves.
#   audiomix-run.sh            (RUN default /tmp/audio-mix-run/proof)
# Exit 1 if any check fails.
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
ENGINE=$(cd "$HERE/../../.." && pwd)
BIN=${EXULT_BIN:-$ENGINE/exult}
case "$BIN" in
/opt/homebrew/* | */tools/bin/* | /Applications/* | /usr/*) echo "audiomix-run.sh: $BIN is not a build-tree binary"; exit 2 ;;
esac
[ -x "$BIN" ] || { echo "audiomix-run.sh: no binary $BIN"; exit 2; }
if pgrep -f 'tools/bin/exult-preview/bin/exult' > /dev/null; then echo "audiomix-run.sh: the preview game is running; not starting"; exit 3; fi
CFG=${EXULT_USER_CFG:-$HOME/Library/Preferences/exult.cfg}
GAMEPATH=$(sed -n '/<silverseed>/,/<\/silverseed>/s:.*<path>\(.*\)</path>.*:\1:p' "$CFG" | head -1)
TOP=${RUN:-/tmp/audio-mix-run/proof}
rc=0
run_case() {	# label options(on|off) data(yes|no) script measure-mode
	label=$1 opt=$2 data=$3 script=$4 mode=$5
	dir="$TOP/$label-$mode"
	rm -rf "$dir"
	mkdir -p "$dir/mods/am/data/music" "$dir/mods/am/data/sfx" "$dir/gamedat" "$dir/saves"
	cp "$HERE"/audiomix/music/*.ogg "$dir/mods/am/data/music/"
	cp "$HERE"/audiomix/sfx/*.wav "$dir/mods/am/data/sfx/"
	if [ "$data" = yes ]; then
		cp "$HERE/audiomix/music_states.txt" "$HERE/audiomix/positional_sound.txt" "$dir/mods/am/data/"
	fi
	cat > "$dir/mods/am.cfg" <<MOD
<mod_info>
 <display_string>
AUDIO MIX TEST
 </display_string>
 <required_version>
  1.7.0git
 </required_version>
 <patch>
 __MOD_PATH__/data
 </patch>
 <gamedat_path>
 $dir/gamedat
 </gamedat_path>
 <savegame_path>
 $dir/saves
 </savegame_path>
</mod_info>
MOD
	YN=no
	[ "$opt" = on ] && YN=yes
	cat > "$dir/exult.cfg" <<CONF
<config>
  <disk>
    <data_path>$ENGINE/data</data_path>
    <game>
      <silverseed>
        <path>$GAMEPATH</path>
        <mods>$dir/mods</mods>
      </silverseed>
    </game>
  </disk>
  <gameplay>
    <skip_splash>yes</skip_splash>
    <cheat>yes</cheat>
  </gameplay>
  <audio>
    <enabled>yes</enabled>
    <sample_rate>44100</sample_rate>
    <stereo>yes</stereo>
    <speech><enabled>no</enabled></speech>
    <midi><enabled>yes</enabled><use_oggs>yes</use_oggs><driver>no</driver></midi>
    <crossfade><enabled>$YN</enabled></crossfade>
    <positional><enabled>$YN</enabled></positional>
  </audio>
</config>
CONF
	LIMIT=$(sed -n 's/^# timeout: *\([0-9]*\).*/\1/p' "$script" | head -1)
	echo "== $label $mode (options $opt, data $data)"
	# AM_PLACE is what the engine's own numbers must be: stock with the option off, the model with it on.
	PLACE=stock
	[ "$opt" = on ] && PLACE=model
	AM_EXPECT=$opt AM_PLACE=$PLACE TESTS=$HERE SHOTS="$dir/shots" \
		SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=disk SDL_AUDIO_DISK_OUTPUT_FILE="$dir/out.raw" \
		EXULT_AUDIOMIX_TRACE=1 \
		EXULT_MUI_TEST="$script" EXULT_MUI_TEST_TIMEOUT=${LIMIT:-120} \
		"$BIN" -c "$dir/exult.cfg" --game silverseed --mod am --nomenu > "$dir/log.txt" 2>&1 || { echo "EXIT $?: crash or abort"; rc=1; }
	grep -E "MUI-TEST (FAIL|DONE)|MUI-TEST info audio" "$dir/log.txt" || true
	grep -q "DONE [0-9]* pass 0 fail" "$dir/log.txt" || rc=1
	python3 "$HERE/audiomix/audiomix-measure.py" "$mode" "$dir/out.raw" "$opt" | tee "$dir/measure.txt" | grep -E "FAIL|MEASURE|DONE" || true
	grep -q "AUDIOMIX DONE [0-9]* pass 0 fail" "$dir/measure.txt" || rc=1
}
mkdir -p "$TOP"
for mode in fade pos; do
	script="$HERE/audiomix/audiomix-$mode.mui"
	run_case nodata off no "$script" $mode
	run_case off off yes "$script" $mode
	run_case on on yes "$script" $mode
done
[ $rc -eq 0 ] && echo "audiomix-run.sh: all runs passed" || echo "audiomix-run.sh: FAILED"
exit $rc
