#!/usr/bin/env bash
# Runs every test, or with an argument like 0/4 the first of four independent parts. Pictures and logs go to test-out/.
set -uo pipefail
GAME=${GAME:-build/pixel-gambit} SELFTEST=${SELFTEST:-build/selftest} PART=${1:-0/1}
mkdir -p test-out/shots
export APPDATA="$PWD/test-out" XDG_CONFIG_HOME="$PWD/test-out"  # a throwaway settings folder: nobody's own settings change
[ -z "${MAC_PRELOAD:-}" ] || export DYLD_INSERT_LIBRARIES="$MAC_PRELOAD"
bad=0; pids=(); names=()
t() { local n=$1; shift; "$@" >"test-out/$n.log" 2>&1 & pids+=($!); names+=("$n"); }
t shots "$GAME" --shots test-out/shots "$PART"
t soak "$GAME" --soak . "$PART"
if [ "${PART%%/*}" = 0 ]; then
  t selftest "$SELFTEST"
  t settings "$GAME" --settings-test
fi
for i in "${!pids[@]}"; do
  wait "${pids[$i]}"; rc=$?; echo "== ${names[$i]}: exit $rc"; cat "test-out/${names[$i]}.log"; [ $rc = 0 ] || bad=1
done
if [ "${PART%%/*}" = 0 ]; then  # alone, as it opens a real window
  "$GAME" --display-test; rc=$?; echo "== display: exit $rc"; [ $rc = 0 ] || bad=1
fi
exit $bad
