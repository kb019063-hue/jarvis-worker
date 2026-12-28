#!/bin/bash
# A pull request alone on main, built, for a trial (tools/watch/q.sh):
#
#   tools/watch/alone.sh main|N [main|N ...]      (as a background process)
#
# In /tmp/sandbox (tools/watch/setup.sh), on origin/main as it is when this
# starts. `main`: built from origin/main, kept as
# $WATCH_STATE/st<MAIN8>/pm/litebird (and the file `at`). N: refs/pull/N/head
# merged into origin/main and built, kept as $WATCH_STATE/keep/aN.litebird,
# with aN.at (`HEAD8 MAIN8`) and aN.log. A line `alone N rc=R HH:MM:SS` for
# each: 0 built; 5 it does not merge with main; 6 it does not build; 7 it
# could not be fetched. `queue done` at the end. One queue at a time: two
# share the build tree.
set -u
W="${WATCH_STATE:-/tmp/watch}"; mkdir -p "$W/keep"
cd /tmp/sandbox || { echo "alone: no /tmp/sandbox (tools/watch/setup.sh)"; exit 9; }
exec 8> "$W/alone.lock"; flock -n 8 || { echo "alone: another queue is running"; exit 9; }
git fetch -q origin main 2> /dev/null
MAIN="$(git rev-parse origin/main)"; M8="${MAIN:0:8}"
for n in "$@"; do
  git merge --abort 2> /dev/null; git checkout -q -f --detach "$MAIN" || { echo "alone $n rc=6 (no checkout)"; continue; }
  if [ "$n" = main ]; then
    if make -j2 all > "$W/keep/main.log" 2>&1; then
      mkdir -p "$W/st$M8/pm"; cp build/litebird "$W/st$M8/pm/litebird"; echo "$M8" > "$W/st$M8/at"; echo "alone main rc=0 $M8 $(date -u +%H:%M:%S)"
    else echo "alone main rc=6 $(date -u +%H:%M:%S)"; fi
    continue
  fi
  git fetch -q origin "+refs/pull/$n/head:refs/remotes/origin/pr$n" 2> /dev/null || { echo "alone $n rc=7 $(date -u +%H:%M:%S)"; continue; }
  H="$(git rev-parse "origin/pr$n")"
  if ! git -c user.name=Lander -c user.email=lander@example.invalid merge -q --no-edit "origin/pr$n" > "$W/keep/a$n.log" 2>&1; then
    git diff --name-only --diff-filter=U >> "$W/keep/a$n.log"; git merge --abort 2> /dev/null; echo "alone $n rc=5 ${H:0:8} $(date -u +%H:%M:%S)"; continue
  fi
  if make -j2 all >> "$W/keep/a$n.log" 2>&1; then
    cp build/litebird "$W/keep/a$n.litebird"; echo "${H:0:8} $M8" > "$W/keep/a$n.at"; echo "alone $n rc=0 ${H:0:8} on $M8 $(date -u +%H:%M:%S)"
  else echo "alone $n rc=6 ${H:0:8} $(date -u +%H:%M:%S)"; fi
done
git checkout -q -f --detach "$MAIN" 2> /dev/null
echo "queue done $(date -u +%H:%M:%S)"
