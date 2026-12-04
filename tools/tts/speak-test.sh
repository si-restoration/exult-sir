#!/bin/zsh
# Speak the read-aloud pronunciation list so each word can be checked by ear (macOS: the system voice
# the game would use, through the same code: the list, the sentence renderer, the pacing).
#
#   tools/tts/speak-test.sh                 the words in tools/tts/test-words.txt
#   tools/tts/speak-test.sh Iolo Batlin     those words
#   tools/tts/speak-test.sh --guess         every entry marked "(guess)" in the list
#   tools/tts/speak-test.sh --all           every entry of the list (about 15 minutes)
#   tools/tts/speak-test.sh --compare ...   each word twice: as the voice says it on its own, then through the list
#   tools/tts/speak-test.sh --patch FILE    a <PATCH>/tts_pronounce.txt to apply on top of the list
#   tools/tts/speak-test.sh --voice ID      a voice identifier (default: the one the game picks)
#   tools/tts/speak-test.sh --sentence "Hark, {}."   say each word in this sentence ({} is the word)
#   tools/tts/speak-test.sh --no-play DIR   render the WAV files into DIR and do not play them
#
# It prints "file  word  spoken form  IPA" and plays the files one after the other with afplay. It never
# reads or writes exult.cfg or saves. The work folder is made with mktemp and removed by its exact path.
set -u
HERE=${0:A:h}
SRC=${HERE:h:h}
LEX=$SRC/data/tts_pronounce.txt
[[ $(uname) == Darwin ]] || { echo "speak-test.sh needs macOS (the system voice)"; exit 1; }
typeset -a ARGS WORDS
ARGS=()
WORDS=()
COMPARE=0
PLAY=1
KEEP=""
LIST=$HERE/test-words.txt
while (( $# )); do
	case $1 in
		--compare) COMPARE=1 ;;
		--guess|--all) ARGS+=($1); LIST="" ;;
		--patch|--voice|--sentence) ARGS+=($1 "$2"); shift ;;
		--no-play) PLAY=0; KEEP=$2; shift ;;
		-*) echo "unknown option $1"; exit 2 ;;
		*) WORDS+=($1); LIST="" ;;
	esac
	shift
done
if [[ -n $LIST ]]; then
	while read -r w; do [[ -n $w && $w != \#* ]] && WORDS+=($w); done < $LIST
fi
for w in $WORDS; do ARGS+=(--word $w); done
WORK=$(mktemp -d "${TMPDIR:-/tmp}/tts-speak-test.XXXXXX") || exit 1
cleanup() { [[ $WORK == ${TMPDIR:-/tmp}/tts-speak-test.* && -d $WORK ]] && rm -rf -- "$WORK"; }
trap cleanup EXIT
echo "building the speech tool..."
clang++ -std=c++17 -O1 -fobjc-arc -I$SRC/audio -x objective-c++ $SRC/audio/speech_mac.mm -x c++ $SRC/audio/Speech.cc $HERE/speak_test.cc \
	-framework AVFoundation -framework Foundation -framework CoreFoundation -o $WORK/speak_test 2> $WORK/build.log || { cat $WORK/build.log; exit 1; }
mkdir -p $WORK/out $WORK/plain
$WORK/speak_test $WORK/out $LEX $ARGS > $WORK/out/index.tsv || exit 1
if (( COMPARE )); then
	$WORK/speak_test $WORK/plain $LEX --plain $ARGS > $WORK/plain/index.tsv || exit 1
fi
if (( ! PLAY )); then
	mkdir -p "$KEEP" && cp $WORK/out/* "$KEEP"/ && echo "rendered into $KEEP"
	[[ $COMPARE == 1 ]] && mkdir -p "$KEEP/plain" && cp $WORK/plain/* "$KEEP/plain"/
	exit 0
fi
while IFS=$'\t' read -r f word spoken ipa; do
	if (( COMPARE )); then
		print -r -- "[$word] on its own"
		afplay $WORK/plain/$f
	fi
	print -r -- "[$word] -> $spoken ${ipa:+(ipa $ipa)}"
	afplay $WORK/out/$f
done < $WORK/out/index.tsv
