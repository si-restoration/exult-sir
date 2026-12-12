#!/bin/zsh
# Test wrapper for tools/test/run-headless.sh -e: puts the read-aloud settings into the run's own exult.cfg
# (the file after -c), then starts the real Exult. Used only by tests/sir/tts_barks_test.sh.
#   TTS_BARKS_REAL   the Exult binary to run
#   TTS_BARKS_TTS    XML for inside <audio>, for example <tts><enabled>on</enabled></tts>
args=("$@")
for ((i = 1; i <= $#args; i++)); do
	if [[ ${args[i]} == -c ]]; then
		cfg=${args[i+1]}
		if [[ -n ${TTS_BARKS_TTS:-} ]]; then
			python3 - "$cfg" "$TTS_BARKS_TTS" <<'PY'
import sys
p, extra = sys.argv[1:3]
s = open(p).read()
s = s.replace("<audio>", "<audio>" + extra, 1)
open(p, "w").write(s)
PY
		fi
	fi
done
exec "$TTS_BARKS_REAL" "$@"
