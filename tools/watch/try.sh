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
#   --files         the pages are the files DIR/NAME.d/*.html, each loaded as
#                   the bytes it is (the browser: a file: URL; this engine: the
#                   path), and DIR/NAME.js is run in each after its load. A
#                   line is `PAGE | question => answer`, PAGE the file's name
#                   without `.html`; an engine that ends a page with a status
#                   other than 0 adds `PAGE | exit status => N`. For what is
#                   decided before a page is text (its encoding; #1024).
#
# DIR/NAME.standard, when it is there: one regular expression a line. The
# questions one of them finds are set apart, counted neither as lost nor as
# mended (tools/watch/compare.py says why): where the standard leads and
# not the browser, by the list of docs/rules/landing.md, "Where the
# standard leads", and by nothing else.
#
# An agent runs this as the landing session does, before it calls a pull
# request finished: main's binary is `git worktree add /tmp/m origin/main`,
# built once, as $WATCH_STATE/pm/litebird, and its own is TRY_LOT=build/litebird.
# The browser needs nothing from the agent: with no /tmp/sandbox,
# tools/watch/chrome.sh takes the checkout it stands in and puts the browser
# into its build/reference (about a minute, once).
set -u
here="$(cd "$(dirname "$0")" && pwd)"
STATE="${WATCH_STATE:-/tmp/watch}"
cases=(); paint=""; files=""
while [ $# -gt 0 ]; do
  case "$1" in
    --cases) cases=(--cases "${2:?--cases SEP}"); shift 2 ;;
    --paint) paint="${2:?--paint PREFIX}"; shift 2 ;;
    --files) files=1; shift ;;
    *) break ;;
  esac
done
name="${1:?try.sh [--cases SEP] [--paint PREFIX] [--files] DIR/NAME [GROUP...]}"; shift
if [ -n "$files" ]; then
  [ -f "$name.js" ] && ls "$name.d"/*.html > /dev/null 2>&1 || { echo "try.sh: no $name.js and $name.d/*.html"; exit 9; }
  [ -z "$paint" ] || { echo "try.sh: --paint is for one page, not for --files"; exit 9; }
  [ -x "$STATE/pm/litebird" ] || { echo "try.sh: no $STATE/pm/litebird (main's binary)"; exit 9; }
  if [ ! -s "$name.chrome" ] || [ "$name.js" -nt "$name.chrome" ] || [ -n "$(find "$name.d" -name '*.html' -newer "$name.chrome" | head -1)" ]; then
    bash "$here/chrome.sh" --files "$name.js" "$name.d"/*.html > "$name.chrome" || { echo "try.sh: the browser: $(tail -c 300 "$name.chrome")"; rm -f "$name.chrome"; exit 1; }
  fi
  each() {  # each BINARY OUT: every page run by a binary of this engine, from its file
    : > "$2"
    for page in "$name.d"/*.html; do
      label="$(basename "$page" .html)"
      ( ulimit -v 1500000; timeout "${TRY_SECONDS:-20}" "$1" --run-script "$name.js" "$page" 2>&1 ) | sed "s/^/$label | /" >> "$2"
      status="${PIPESTATUS[0]}"
      [ "$status" = 0 ] || echo "$label | exit status => $status" >> "$2"
    done
  }
  each "$STATE/pm/litebird" "$name.main"
  lot="${TRY_LOT:-$STATE/lot/litebird}"
  if [ -x "$lot" ]; then each "$lot" "$name.lot"; else rm -f "$name.lot"; fi
  python3 "$here/compare.py" ${cases[@]+"${cases[@]}"} "$name" "$@"
  exit $?
fi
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
