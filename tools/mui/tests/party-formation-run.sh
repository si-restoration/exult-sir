#!/bin/sh
# Run party-formation.mui headless (SDL dummy video, no window) with the party and hold logs on, then check
# the party's tile log (party-formation-check.py).
#   tools/mui/tests/party-formation-run.sh        (RUN folder: $RUN or /tmp/party-formation-run/mui)
# Needs Serpent Isle (path read from the user's exult.cfg, read only). Never touches saves or tools/bin.
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
RUN=${RUN:-/tmp/party-formation-run/mui}
mkdir -p "$RUN"
rm -f "$RUN"/party.log.* "$RUN"/party.log "$RUN"/hold.log
PARTYLOG="$RUN/party.log" EXULT_PARTY_LOG="$RUN/party-steps.log" EXULT_HOLD_LOG="$RUN/hold.log" RUN=$RUN \
	sh "$HERE/run.sh" "$HERE/party-formation.mui"
python3 "$HERE/party-formation-check.py" "$RUN/party.log"
