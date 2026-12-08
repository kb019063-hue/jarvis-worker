#!/bin/bash
# One page of a trial, three ways:
#
#   tools/watch/try.sh [--cases SEP] [--paint PREFIX] DIR/NAME [GROUP...]
#
# DIR/NAME.html and DIR/NAME.js (which begins `function OUT(s) { console.log(s); }`
# and gives OUT lines `question => answer`) are run in the reference browser
# (tools/watch/chrome.sh; once: DIR/NAME.chrome is kept until the page or the
# script changes), by main's binary ($WATCH_STATE/pm/litebird) and, when it is
# there, by the binary with the pull request ($WATCH_STATE/lot/litebird, or
# $TRY_LOT). Then tools/watch/compare.py says what differs from the browser on
# main and with it, what was mended and what was LOST.
#
#   --cases SEP     the lines of one case share their question up to the last
#                   SEP (compare.py says what a case is, and why it is the
#                   case that is counted). Status 2 when a case is lost; a
#                   line, without this.
#   --paint PREFIX  the lines `PREFIX painted "text" => colour` of this engine
#                   are what it paints (tools/watch/paint_lines.py), and not
#                   what its script says; the browser's are its script's.
#
# An agent runs this as the landing session does, before it calls a pull
# request finished: main's binary is `git worktree add /tmp/m origin/main`,
# built once, as $WATCH_STATE/pm/litebird, and its own is TRY_LOT=build/litebird.
set -u
here="$(cd "$(dirname "$0")" && pwd)"
STATE="${WATCH_STATE:-/tmp/watch}"
cases=(); paint=""
while [ $# -gt 0 ]; do
  case "$1" in
    --cases) cases=(--cases "${2:?--cases SEP}"); shift 2 ;;
    --paint) paint="${2:?--paint PREFIX}"; shift 2 ;;
    *) break ;;
  esac
done
name="${1:?try.sh [--cases SEP] [--paint PREFIX] DIR/NAME [GROUP...]}"; shift
[ -f "$name.html" ] && [ -f "$name.js" ] || { echo "try.sh: no $name.html and $name.js"; exit 9; }
if [ ! -s "$name.chrome" ] || [ "$name.html" -nt "$name.chrome" ] || [ "$name.js" -nt "$name.chrome" ]; then
  bash "$here/chrome.sh" "$name.html" "$name.js" > "$name.chrome" || { echo "try.sh: the browser: $(head -c 300 "$name.chrome")"; rm -f "$name.chrome"; exit 1; }
fi
one() {  # one BINARY OUT: the page run by a binary of this engine, its memory and its time bounded
  ( ulimit -v 1500000
    if [ -n "$paint" ]; then
      timeout "${TRY_SECONDS:-60}" "$1" --run-script "$name.js" "$name.html" 2>&1 | grep -v "^$paint painted " > "$2"
      timeout "${TRY_SECONDS:-60}" python3 "$here/paint_lines.py" "$1" "$name.html" "$paint" >> "$2"
    else
      timeout "${TRY_SECONDS:-60}" "$1" --run-script "$name.js" "$name.html" > "$2" 2>&1
    fi )
}
[ -x "$STATE/pm/litebird" ] || { echo "try.sh: no $STATE/pm/litebird (main's binary)"; exit 9; }
one "$STATE/pm/litebird" "$name.main"
lot="${TRY_LOT:-$STATE/lot/litebird}"
if [ -x "$lot" ]; then one "$lot" "$name.lot"; else rm -f "$name.lot"; fi
python3 "$here/compare.py" ${cases[@]+"${cases[@]}"} "$name" "$@"
