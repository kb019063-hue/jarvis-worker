#!/bin/bash
# The lot, built and tested in the landing session's sandbox, beside CI:
#
#   tools/watch/sandbox.sh [--here] [--as NAME] [COMMAND...]
#
# In /tmp/sandbox (the worktree tools/watch/setup.sh makes): the head of
# the lot ($WATCH_STATE/lot.head) is checked out, then `make -j2 all`, then
# `make -j2 test`, then every COMMAND in its order, each one argument, run
# there by bash. A COMMAND is a member's own check, on the lot's build:
#
#   tools/watch/sandbox.sh "make reference-diff" \
#       "python3 tools/fuzz/fuzz_network.py --binary build/litebird --timeout 10"
#
# It writes a line to $WATCH_STATE/sandbox.status when each has ended,
# which tools/watch/look.sh prints:
#
#   sandbox: 42d2735 Empty rows in "Open tasks" where no open pull request ...
#   build exit 0 21:52:10
#   test exit 0 21:55:58: All 740 engine test suites passed
#   1 exit 0 21:56:40: make reference-diff: 28 pages measured, 129 boxes ...
#
# and what each printed to sandbox.build.log, sandbox.test.log,
# sandbox.1.log and so on, beside it. Status 0 when all of them ended with
# 0. The commands are run also when a suite has failed; none of it is,
# when the build has.
#
#   --here      what is checked out in /tmp/sandbox now, and not the lot's
#               head: a trial, the lot with one more pull request merged
#               there by hand (`git -C /tmp/sandbox merge origin/prN`),
#               before a pull request that is old or large is taken
#   --as NAME   NAME.status and NAME.*.log, so that a trial does not write
#               over what was said of the lot
#
# It takes minutes: six or seven in a sandbox that is new, two or three
# after that. Start it as a process of its own and go on with the watch: a
# command that starts it in the background does not return before it has
# ended. A run that is still going when this is started again is ended
# first, with what it started, and its status says so: there is one
# worktree, and what the earlier run was building is not the lot any more.
#
# Until 3 December 2026 the three commands were typed at every lot, with
# the name of a log changed by hand for each trial, and an earlier build
# was ended with `pkill -f "make -j2 all"`, which that day ended the shell
# that ran it as well: its own command line has those words in it.
set -u
STATE="${WATCH_STATE:-/tmp/watch}"
SB="${WATCH_SANDBOX:-/tmp/sandbox}"
# All of it is one function, so that bash has read the whole file before the
# first build begins: the landing session changes its tools in /tmp/own
# while a run that was started from there is still going, and a script
# that is read on as it runs goes on in the middle of another line.
run() {
  local name=sandbox here="" old was rest status rc said bad i c
  while [ $# -gt 0 ]; do
    case "$1" in
      --here) here=1; shift ;;
      --as) name="${2:?--as NAME}"; shift 2 ;;
      *) break ;;
    esac
  done
  [ -d "$SB" ] || { echo "sandbox: no $SB (tools/watch/setup.sh makes it)"; exit 9; }
  mkdir -p "$STATE"

  # The run before this one, if it is still going: itself first, so that it
  # does not go on to its next step, then everything it started.
  below() { local c; for c in $(pgrep -P "$1" 2> /dev/null); do echo "$c"; below "$c"; done; }
  old=""; was=""; [ -s "$STATE/sandbox.pid" ] && read -r old was < "$STATE/sandbox.pid"
  if [ -n "${old:-}" ] && [ "$old" != "$$" ] && tr '\0' ' ' < "/proc/$old/cmdline" 2> /dev/null | grep -q "sandbox\.sh"; then
    rest="$(below "$old")"
    # shellcheck disable=SC2086
    kill "$old" $rest 2> /dev/null
    sleep 1
    # shellcheck disable=SC2086
    kill -9 "$old" $rest 2> /dev/null
    echo "ended $(date -u +%H:%M:%S), unfinished, by the run that was started then" >> "$STATE/${was:-sandbox}.status"
    echo "sandbox: the run that was going (pid $old) is ended"
  fi
  echo "$$ $name" > "$STATE/sandbox.pid"

  # What the run before this one printed under the same name goes first: a
  # log that is there is this run's.
  status="$STATE/$name.status"; rm -f "$status" "$STATE/$name.build.log" "$STATE/$name.test.log" "$STATE/$name".[0-9]*.log
  cd "$SB" || exit 9
  if [ -z "$here" ]; then
    [ -s "$STATE/lot.head" ] || { echo "sandbox: no lot was built ($STATE/lot.head)"; exit 9; }
    git checkout -q -f --detach "$(cat "$STATE/lot.head")" \
      || { echo "$name: the lot's head $(cut -c1-7 "$STATE/lot.head") could not be checked out in $SB" | tee "$status"; exit 9; }
  fi
  plain() { sed 's/\x1b\[[0-9;]*m//g'; }
  echo "$name: $(git log --format='%h %s' -1 | cut -c1-90)" > "$status"

  make -j2 all > "$STATE/$name.build.log" 2>&1; rc=$?
  echo "build exit $rc $(date -u +%H:%M:%S)" >> "$status"
  if [ $rc -ne 0 ]; then
    grep -a -m 3 -E "error|Error" "$STATE/$name.build.log" | plain | cut -c1-200 | sed 's/^/  /' >> "$status"
    rm -f "$STATE/sandbox.pid"; exit 1
  fi

  bad=0
  make -j2 test > "$STATE/$name.test.log" 2>&1; rc=$?
  said="$(grep -a -E -o 'All [0-9]+ engine test suites passed' "$STATE/$name.test.log" | tail -1)"
  echo "test exit $rc $(date -u +%H:%M:%S): ${said:-no line that all suites passed}" >> "$status"
  if [ $rc -ne 0 ]; then
    bad=1
    grep -a . "$STATE/$name.test.log" | plain | tail -4 | cut -c1-200 | sed 's/^/  /' >> "$status"
  fi

  i=0
  for c in "$@"; do
    i=$((i + 1))
    bash -c "$c" > "$STATE/$name.$i.log" 2>&1; rc=$?
    echo "$i exit $rc $(date -u +%H:%M:%S): $c: $(grep -a . "$STATE/$name.$i.log" | plain | tail -1 | cut -c1-160)" >> "$status"
    [ $rc -eq 0 ] || bad=1
  done
  rm -f "$STATE/sandbox.pid"
  return $bad
}
run "$@"; exit $?
