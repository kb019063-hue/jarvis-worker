#!/bin/bash
# One page of a trial, three ways:
#
#   tools/watch/try.sh DIR/NAME [GROUP...]
#
# DIR/NAME.html and DIR/NAME.js (which begins `function OUT(s) { console.log(s); }`
# and gives OUT lines `question => answer`) are run in the reference browser
# (tools/watch/chrome.sh; once: DIR/NAME.chrome is kept until the page or the
# script changes), by main's binary ($WATCH_STATE/pm/litebird) and, when it is
# there, by the binary with the pull request ($WATCH_STATE/lot/litebird, or
# $TRY_LOT). Then tools/watch/compare.py says what differs from the browser on
# main and with it, what was mended and what was LOST. Its status is 2 when a
# line is lost.
set -u
here="$(cd "$(dirname "$0")" && pwd)"
STATE="${WATCH_STATE:-/tmp/watch}"
name="${1:?try.sh DIR/NAME [GROUP...]}"; shift
[ -f "$name.html" ] && [ -f "$name.js" ] || { echo "try.sh: no $name.html and $name.js"; exit 9; }
if [ ! -s "$name.chrome" ] || [ "$name.html" -nt "$name.chrome" ] || [ "$name.js" -nt "$name.chrome" ]; then
  bash "$here/chrome.sh" "$name.html" "$name.js" > "$name.chrome" || { echo "try.sh: the browser: $(head -c 300 "$name.chrome")"; rm -f "$name.chrome"; exit 1; }
fi
one() {  # one BINARY OUT: the page run by a binary of this engine, its memory and its time bounded
  ( ulimit -v 1500000; timeout 60 "$1" --run-script "$name.js" "$name.html" > "$2" 2>&1 )
}
[ -x "$STATE/pm/litebird" ] || { echo "try.sh: no $STATE/pm/litebird (main's binary)"; exit 9; }
one "$STATE/pm/litebird" "$name.main"
lot="${TRY_LOT:-$STATE/lot/litebird}"
if [ -x "$lot" ]; then one "$lot" "$name.lot"; else rm -f "$name.lot"; fi
python3 "$here/compare.py" "$name" "$@"
