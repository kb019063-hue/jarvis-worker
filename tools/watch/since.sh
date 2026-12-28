#!/bin/bash
# Every comment written in the repository since an hour of a day, oldest
# first, one line each: the hour, the pull request, the comment's id, and
# the first CHARS characters of its text.
#
#   tools/watch/since.sh HH:MM[:SS] [CHARS [YYYY-MM-DD]]
#
# Asked when a watch begins (since the merge that ended the last one),
# before a lot is landed and before the handover: what an agent answered
# is read before it is acted on. The day is today's (UTC) when not given.
set -u
t="${1:?since.sh HH:MM[:SS] [CHARS [YYYY-MM-DD]]}"; chars="${2:-260}"; day="${3:-$(date -u +%Y-%m-%d)}"
case "$t" in *:*:*) ;; *) t="$t:00" ;; esac
repo="$(gh repo view --json nameWithOwner --jq .nameWithOwner)" || exit 9
gh api --paginate "repos/$repo/issues/comments?since=${day}T${t}Z&sort=created&direction=asc&per_page=100" \
  --jq '.[] | select(.created_at >= "'"${day}T${t}Z"'") | [.created_at[11:19], "#" + (.issue_url | split("/") | last), "[" + (.id | tostring) + "]", (.body[0:'"$chars"'] | gsub("[\n\r]+"; " "))] | join(" ")'
