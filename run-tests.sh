#!/usr/bin/env bash
# Runs every test, or with an argument like 0/4 the first of four independent parts. Pictures and logs go to test-out/.
# Set SKIM=1 on machines without a GPU: every check still runs on every frame, but only saved frames are fully drawn.
set -uo pipefail
GAME=${GAME:-build/pixel-gambit} SELFTEST=${SELFTEST:-build/selftest} PART=${1:-0/1}
mkdir -p test-out/shots
export APPDATA="$PWD/test-out" XDG_CONFIG_HOME="$PWD/test-out"  # a throwaway settings folder: nobody's own settings change
[ -z "${MAC_PRELOAD:-}" ] || export DYLD_INSERT_LIBRARIES="$MAC_PRELOAD"
bad=0; pids=(); names=()
stamp() { while IFS= read -r l; do printf "[%3ds] %s: %s\n" $SECONDS "$1" "$l"; done; }
if [ "${PART%%/*}" = 0 ]; then  # first and alone, as it opens a real window
  "$GAME" --display-test; rc=$?; echo "== display: exit $rc"; [ $rc = 0 ] || bad=1
fi
t() { local n=$1; shift; { "$@" 2>&1; rc=$?; echo "exit $rc"; exit $rc; } > >(tee "test-out/$n.log" | stamp "$n") & pids+=($!); names+=("$n"); }
t shots "$GAME" --shots test-out/shots "$PART"
t soak "$GAME" --soak . "$PART"
if [ "${PART%%/*}" = 0 ]; then
  t selftest "$SELFTEST"
  t settings "$GAME" --settings-test
fi
for i in "${!pids[@]}"; do
  wait "${pids[$i]}"; rc=$?; echo "== ${names[$i]}: exit $rc"; [ $rc = 0 ] || bad=1
done
exit $bad
