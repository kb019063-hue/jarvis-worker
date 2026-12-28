#!/bin/bash
# One page of a trial for a pull request built by tools/watch/alone.sh:
#
#   tools/watch/q.sh N DIR/NAME [SECONDS [try.sh options]]
#
# $WATCH_STATE/pgs/DIR/NAME.html and .js (or NAME.d with --files) are run by
# tools/watch/try.sh with main's binary of aN.at and with keep/aN.litebird,
# one run at a time (a lock: two runs write into each other). Everything is
# copied to $WATCH_STATE/res/N.NAME.{cmp,chrome,main,lot,mainat,out}; one
# line: the count line, then `rc=R #N HEAD8 MAIN8 HH:MM:SS` (R 0 nothing
# lost, 2 lines lost, 1 the run failed).
set -u
W="${WATCH_STATE:-/tmp/watch}"; here="$(cd "$(dirname "$0")" && pwd)"
n="${1:?q.sh N DIR/NAME [SECONDS [try.sh options]]}"; p="${2:?q.sh N DIR/NAME}"; secs="${3:-60}"; shift; shift; [ $# -gt 0 ] && shift
name="$(basename "$p")"; read -r H M < "$W/keep/a$n.at" || { echo "q: no $W/keep/a$n.at (tools/watch/alone.sh $n)"; exit 9; }
[ -x "$W/st$M/pm/litebird" ] || { echo "q: no $W/st$M/pm/litebird (tools/watch/alone.sh main)"; exit 9; }
mkdir -p "$W/res"
exec 9> "$W/q.lock"; flock 9
WATCH_STATE="$W/st$M" TRY_LOT="$W/keep/a$n.litebird" TRY_SECONDS="$secs" bash "$here/try.sh" "$@" "$W/pgs/$p" > "$W/pgs/$p.cmp" 2>&1; rc=$?
for x in cmp chrome main lot; do cp "$W/pgs/$p.$x" "$W/res/$n.$name.$x" 2> /dev/null; done; echo "$M" > "$W/res/$n.$name.mainat"
line="$(grep -m1 ' lines; differ from the browser' "$W/pgs/$p.cmp")"; [ -n "$line" ] || line="$name: $(head -c 200 "$W/pgs/$p.cmp" | tr '\n' ' ')"
echo "$line rc=$rc #$n $H $M $(date -u +%H:%M:%S)" | tee "$W/res/$n.$name.out"
