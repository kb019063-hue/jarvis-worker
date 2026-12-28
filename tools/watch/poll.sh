#!/bin/bash
# One look at everything that can change under a watch, for the landing
# session:
#
#   tools/watch/poll.sh [SINCE]     SINCE as 2026-11-28T14:00:00Z; eight minutes ago when left out
#
# It prints the hour and main; what `watch.sh cands` says (with what it
# writes to stderr: a draft that is finished, a claim that is no draft, a
# head it does not take and why); the open pull requests, with what GitHub
# says of merging each; the comments since SINCE that are not the landing
# session's own; the pushes to other branches; what was merged or closed;
# and the last line of `rule.py`. It changes nothing and writes no beat of
# its own (`cands` does).
#
# Until 28 November 2026 this was written again by hand in /tmp at the
# beginning of every watch, six times that day alone, each time a little
# differently: once with a list of closed pull requests that stopped at the
# eight newest, so that two of a lot of three were not in it.
set -u
cd "$(git rev-parse --show-toplevel)" || exit 9
R="$(git remote get-url origin | sed -E 's#^.*github\.com[:/]##; s#\.git$##')"
NAME="${WATCH_NAME:-Lander}"
mine="refs/heads/$(git rev-parse --abbrev-ref HEAD)"
since="${1:-$(date -u -d '8 minutes ago' +%Y-%m-%dT%H:%M:%SZ)}"
echo "== $(date -u +%H:%M:%S) main $(timeout 20 git ls-remote origin refs/heads/main | cut -c1-7)  (since $since)"
echo "cands: $(timeout 85 tools/watch/watch.sh cands 2>&1 | cut -c1-420)"
echo "-- open:"
timeout 20 gh pr list --limit 100 --json number,title,isDraft,mergeStateStatus,headRefOid,updatedAt \
  --jq '.[] | select(.title | test("^BOARD") | not) | "#\(.number)\(if .isDraft then " draft" else "" end) \(.mergeStateStatus) \(.headRefOid[0:7]) \(.updatedAt[11:19]) \(.title[0:64])"'
# A status begins with the landing session's name, so the list of comments
# below, which leaves that name's out, would never show one that somebody
# else wrote (28 November, 17:06 and 17:12: found only by listing them).
# The watch's own status is one comment, written at `start` and rewritten
# at every look: any other line here is to be read.
echo "-- status lines put on the board since:"
timeout 30 gh api "repos/$R/issues/comments?since=$since&per_page=100&sort=created&direction=asc" \
  --jq ".[] | select(.created_at > \"$since\") | select(.body | test(\"^[A-Za-z]+: WATCH (ON|OFF)\")) | \"\(.created_at[11:19]) [\(.id)] \(.body | split(\"\n\")[0] | .[0:110])\""
echo "-- comments, not $NAME's:"
timeout 30 gh api "repos/$R/issues/comments?since=$since&per_page=100&sort=created&direction=asc" \
  --jq ".[] | select(.body | test(\"^$NAME:\") | not) | \"\(.created_at[11:19]) #\(.issue_url | split(\"/\") | last) [\(.id)] \(.body[0:330] | gsub(\"\n\"; \" \"))\""
echo "-- pushes to other branches:"
timeout 30 gh api "repos/$R/activity?per_page=60" \
  --jq ".[] | select(.timestamp > \"$since\") | select(.ref != \"$mine\") | \"\(.timestamp[11:19]) \(.activity_type) \(.ref | sub(\"refs/heads/\"; \"\")) \(.before[0:7])..\(.after[0:7])\""
# The closed ones by when they last changed, not by their numbers: `gh pr
# list --state closed` gives the newest numbers, and #487, opened on 28
# November and closed on 30 November at 13:03, was not among its forty.
echo "-- merged or closed since:"
timeout 20 gh api "repos/$R/pulls?state=closed&sort=updated&direction=desc&per_page=40" \
  --jq ".[] | select((.closed_at // \"\") > \"$since\") | \"#\(.number) \(if .merged_at then \"MERGED\" else \"CLOSED\" end) \(.closed_at[11:19]) \(.title[0:60])\""
echo "-- rule: $(timeout 40 python3 tools/watch/rule.py 2>&1 | tail -1)"
