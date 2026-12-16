#!/bin/bash
# A lot built whole here, before it is pushed:
#
#   tools/watch/prelot.sh N [N ...]      (as a background process)
#
# In /tmp/sandbox (tools/watch/setup.sh), on origin/main as it is when this
# starts: refs/pull/N/head of each N merged in the order given, then
# `make -j2 all`, kept as $WATCH_STATE/keep/prelot.litebird with prelot.at
# (`MAIN8 N N ...`). The lot's run on GitHub says that the lot builds and
# that the suites pass; what a page loses when two heads meet, only a build
# of both shows (tools/watch/asklot.py asks it). `prelot rc=R`: 0 built; 5 a
# head does not merge on the ones before it (the conflict's files in
# prelot.log); 6 it does not build. It shares the build tree with
# tools/watch/alone.sh and takes the same lock: one of them at a time.
set -u
W="${WATCH_STATE:-/tmp/watch}"; mkdir -p "$W/keep"
cd /tmp/sandbox || { echo "prelot: no /tmp/sandbox (tools/watch/setup.sh)"; exit 9; }
exec 8> "$W/alone.lock"; flock -n 8 || { echo "prelot: a queue of alone.sh is running"; exit 9; }
[ $# -gt 0 ] || { echo "prelot: no pull request named"; exit 9; }
git fetch -q origin main 2> /dev/null
MAIN="$(git rev-parse origin/main)"; M8="${MAIN:0:8}"
git merge --abort 2> /dev/null; git checkout -q -f --detach "$MAIN" || { echo "prelot rc=6 (no checkout)"; exit 6; }
: > "$W/keep/prelot.log"
for n in "$@"; do
  git fetch -q origin "+refs/pull/$n/head:refs/remotes/origin/pr$n" 2> /dev/null || { echo "prelot rc=7 at #$n $(date -u +%H:%M:%S)"; exit 7; }
  if ! git -c user.name=Lander -c user.email=lander@example.invalid merge -q --no-edit "origin/pr$n" >> "$W/keep/prelot.log" 2>&1; then
    git diff --name-only --diff-filter=U >> "$W/keep/prelot.log"; git merge --abort 2> /dev/null
    echo "prelot rc=5 at #$n $(date -u +%H:%M:%S)"; exit 5
  fi
  echo "merged #$n $(git rev-parse --short=8 "origin/pr$n")"
done
if make -j2 all >> "$W/keep/prelot.log" 2>&1; then
  cp build/litebird "$W/keep/prelot.litebird"; echo "$M8 $*" > "$W/keep/prelot.at"; echo "prelot rc=0 on $M8: $* $(date -u +%H:%M:%S)"
else echo "prelot rc=6 $(date -u +%H:%M:%S)"; exit 6; fi
