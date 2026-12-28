#!/bin/bash
# One look of a watch, as the landing session reads it between two lots:
#
#   tools/watch/look.sh [SINCE]     SINCE as 2026-12-03T20:32:00Z; the last look when left out
#
# poll.sh prints everything that can change under a watch, and most of it
# has not changed since the look before. This prints what the landing
# session reads every few minutes:
#
#   - the hour, main, and what `watch.sh cands` says;
#   - the comments that are not its own, the pushes to other branches, and
#     what was merged or closed, since the look before (or SINCE: give the
#     end of the last watch at the first look of a new one);
#   - the lot (`watch.sh lot`), the claims that are no drafts (`watch.sh
#     drafts`), and what the sandbox's build of the lot said
#     ($WATCH_STATE/sandbox.status, written by tools/watch/sandbox.sh);
#   - every open pull request under a name the person has retired
#     (tools/ci/retired.txt, as main has it), finished or not: none is
#     taken, and the person is told;
#   - the hour again.
#
# The whole of what poll.sh printed, with the list of the open pull
# requests, is in $WATCH_STATE/poll.out, and the look before in poll.prev.
#
# It is run from the lot's checkout, and uses the tools that lie beside it:
# `bash /tmp/own/tools/watch/look.sh` once the watch has a commit of its
# own there.
#
# Until 3 December 2026 this was written again by hand in /tmp at the
# beginning of a watch, as poll.sh had been before it, and with a pattern
# for the hours already read that was typed anew at every look: eighteen
# of them in the watch of 19:10 that day.
set -u
cd "$(git rev-parse --show-toplevel)" || exit 9
T="$(dirname "$(readlink -f "$0")")"
STATE="${WATCH_STATE:-/tmp/watch}"
mkdir -p "$STATE"
now="$(date -u +%Y-%m-%dT%H:%M:%SZ)"
since="${1:-$(cat "$STATE/look.at" 2>/dev/null)}"
[ -e "$STATE/poll.out" ] && cp "$STATE/poll.out" "$STATE/poll.prev"
# With no SINCE and no look before, poll.sh looks eight minutes back.
# shellcheck disable=SC2086
bash "$T/poll.sh" $since > "$STATE/poll.out" 2>&1
# The next look begins where this one began, and not where it ended: a
# comment written while this one ran is in one of the two, or in both.
echo "$now" > "$STATE/look.at"
sed -n '1,/^-- open:/p' "$STATE/poll.out" | grep -v '^-- open:' | cut -c1-900
sed -n '/^-- status lines put on the board since:/,$p' "$STATE/poll.out" | cut -c1-700
bash "$T/watch.sh" lot 2>&1 | tail -2 | cut -c1-240
bash "$T/watch.sh" drafts 2>&1 | tail -3 | cut -c1-240
cat "$STATE/sandbox.status" 2>/dev/null
names="$(git show origin/main:tools/ci/retired.txt 2>/dev/null | awk '$2 ~ /^[0-9][0-9][0-9][0-9]-/ {print $1}' | paste -sd'|')"
if [ -n "$names" ]; then
  timeout 30 gh pr list --state open --limit 100 --json number,title,body \
    --jq ".[] | select((.body // \"\") | test(\"(?mi)^Agent: *($names)\\\\b\")) | \"!! #\(.number) is under a retired name, and is not taken. Tell the person: \(.title[0:80])\"" 2>/dev/null
fi
date -u +%H:%M:%S
