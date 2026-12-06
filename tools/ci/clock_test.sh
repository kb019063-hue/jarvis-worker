#!/bin/bash
# The tests of the tools, run again with the clock moved forward.
#
#   bash tools/ci/clock_test.sh [OFFSET...]   # default: +400.54d (400 days and 13 hours)
#   bash tools/ci/clock_test.sh --list        # the tests it runs, and nothing else
#   CLOCK_TEST_ONLY=takeup bash tools/ci/clock_test.sh   # those of them that match
#   bash tools/ci/clock_test.sh --self-test   # that a moved clock is seen at all
#
# Which tests: every command of .github/workflows/ci.yml that is a tool's own
# test and needs no build: `python3|bash|sh tools/... --self-test` and
# `bash tools/.../..._test.sh`. A test that is added to CI is in this list
# from then on. Status 1 when one of them fails at an offset, with the end
# of what it printed; 0 when all pass.
#
# Why: a test with a date written into it, of a tool that reads the clock,
# passes until the clock has gone far enough, and then fails for everybody
# at once. tools/watch/takeup_test.sh had a board dated 2026-12-04T03:04Z,
# and tools/watch/takeup.sh reads the board "since two days ago". On 6
# December 2026 at 03:04 UTC the test began to fail (29 of 31), and with it
# "Documentation shape", which the rule on `main` asks for on every head
# commit: nothing could be merged. The watch's own pull request (#829) had
# passed that job at 02:58 and was merged at 03:14; `main`'s own run on the
# merge was the first to fail. #831 mended the test at 03:37. With the clock
# set to 03:03 that morning the test as it was passes, and at 03:05 it
# fails: that is what this script does, for every such test, 400 days ahead.
#
# How: libfaketime, a library that is loaded in front of the C library and
# answers the clock's questions (`date`, Python's `datetime.now()`, git's
# commit dates). It is taken from $LIBFAKETIME, from where Debian's package
# puts it, or built by `pip install libfaketime==3.0.1` in a directory of
# its own. Where none of the three gives one that moves the clock, this
# script says so in a notice and ends with 0: a download that failed is not
# a test that failed. The clock that measures how long something takes
# (CLOCK_MONOTONIC) is left alone: with it moved, tools/ci/one_suite.py's
# own test waits on a pipe for four minutes.
set -u
cd "$(git rev-parse --show-toplevel)" || exit 9
PINNED="libfaketime==3.0.1"
DEFAULT_OFFSET="+400.54d"

tests() {  # the tools' own tests that CI runs and that need no build, one a line
  sed -E 's/^[[:space:]]*(run:[[:space:]]*)?//' .github/workflows/ci.yml \
    | grep -E '^(python3|bash|sh) tools/[A-Za-z0-9_./-]+( --self-test|_test\.sh)$' \
    | grep -v 'clock_test\.sh' | grep -E -- "${CLOCK_TEST_ONLY:-.}" | sort -u
}

moves() {  # moves LIB: does it move the clock here?
  local year; year="$(LD_PRELOAD="$1" FAKETIME="+800d" FAKETIME_DONT_FAKE_MONOTONIC=1 DONT_FAKE_MONOTONIC=1 date -u +%Y 2>/dev/null)"
  [ -n "$year" ] && [ "$year" -gt "$(date -u +%Y)" ]
}

library() {  # prints the path of a libfaketime that moves the clock, or nothing
  local c dir
  for c in "${LIBFAKETIME:-}" /usr/lib/x86_64-linux-gnu/faketime/libfaketime.so.1 /usr/lib/faketime/libfaketime.so.1; do
    [ -n "$c" ] && [ -f "$c" ] && moves "$c" && { echo "$c"; return 0; }
  done
  dir="${CLOCK_TEST_DIR:-${RUNNER_TEMP:-/tmp}/clock-test}"
  if [ ! -x "$dir/bin/python" ]; then
    python3 -m venv "$dir" > /dev/null 2>&1 || return 0
    "$dir/bin/pip" install --quiet "$PINNED" > "$dir/pip.log" 2>&1 || return 0
  fi
  c="$("$dir/bin/python" -c 'import libfaketime, os; print(os.path.join(os.path.dirname(libfaketime.__file__), "vendor", "libfaketime", "src", "libfaketime.so.1"))' 2>/dev/null)"
  [ -n "$c" ] && [ -f "$c" ] && moves "$c" && echo "$c"
  return 0
}

at() {  # at LIB OFFSET COMMAND: the command, with the clock moved
  LD_PRELOAD="$1" FAKETIME="$2" FAKETIME_DONT_FAKE_MONOTONIC=1 DONT_FAKE_MONOTONIC=1 timeout 300 bash -c "$3"
}

case "${1:-}" in
--list) tests; exit 0 ;;
esac

LIB="$(library)"
if [ -z "$LIB" ]; then
  echo "::notice title=clock_test::no libfaketime that moves the clock could be had here ($PINNED by pip, or \$LIBFAKETIME): the tools' tests were not run with the clock moved"
  exit 0
fi

if [ "${1:-}" = "--self-test" ]; then
  # A test as takeup_test.sh was: a line dated now, read "since two days ago".
  bad=0
  bomb="[ $(date -u +%s) -ge \"\$(date -u -d '2 days ago' +%s)\" ]"
  bash -c "$bomb" || { echo "  [FAIL] a line dated now is read 'since two days ago' with the clock as it is"; bad=1; }
  at "$LIB" "+1d" "$bomb" || { echo "  [FAIL] ...and with the clock a day on"; bad=1; }
  if at "$LIB" "+3d" "$bomb"; then echo "  [FAIL] ...and not with the clock three days on: the moved clock was not seen by \`date\`"; bad=1; fi
  if at "$LIB" "$DEFAULT_OFFSET" "$bomb"; then echo "  [FAIL] ...nor at the offset this script uses ($DEFAULT_OFFSET)"; bad=1; fi
  py="import datetime, sys; sys.exit(0 if datetime.datetime.now(datetime.timezone.utc).timestamp() - $(date -u +%s) < 86400 else 1)"
  python3 -c "$py" || { echo "  [FAIL] Python's clock is within a day of now, as it is"; bad=1; }
  if at "$LIB" "$DEFAULT_OFFSET" "python3 -c '$py'"; then echo "  [FAIL] ...and not with the clock moved: the moved clock was not seen by Python"; bad=1; fi
  n="$(tests | wc -l)"
  [ "$n" -ge 15 ] || { echo "  [FAIL] the tests read out of ci.yml: $n, fewer than 15"; bad=1; }
  for must in "bash tools/watch/takeup_test.sh" "bash tools/watch/land_test.sh" "python3 tools/ci/check_pr.py --self-test"; do
    tests | grep -qxF "$must" || { echo "  [FAIL] the tests read out of ci.yml have no '$must'"; bad=1; }
  done
  if tests | grep -q 'clock_test\|--binary'; then echo "  [FAIL] the tests read out of ci.yml have this script itself, or one that needs a build"; bad=1; fi
  [ $bad -eq 0 ] && echo "clock_test --self-test: the moved clock is seen by date and by Python, and $n tests are read out of ci.yml"
  exit $bad
fi

[ $# -gt 0 ] || set -- "$DEFAULT_OFFSET"
failed=0; ran=0
for offset in "$@"; do
  echo "clock $offset: $(at "$LIB" "$offset" 'date -u "+%Y-%m-%d %H:%M"') UTC"
  while IFS= read -r command; do
    [ -n "$command" ] || continue
    ran=$((ran + 1))
    if out="$(at "$LIB" "$offset" "$command" 2>&1)"; then
      echo "  ok    $command: $(echo "$out" | tail -1 | cut -c1-80)"
    else
      failed=$((failed + 1))
      echo "  FAIL  $command, with the clock at $offset. The end of what it printed:"
      echo "$out" | tail -25 | cut -c1-300 | sed 's/^/        /'
    fi
  done < <(tests)
done
if [ $failed -gt 0 ]; then
  echo "clock_test: $failed of $ran failed with the clock moved. A test that passes with the clock as it is (the step before this one runs them so) has a date written into it, or into what it gives its tool, and the tool reads the clock: give the tool its \"now\" or its \"since\" from the test, as tools/watch/takeup_test.sh does with TAKEUP_SINCE"
  exit 1
fi
echo "clock_test: $ran passed with the clock moved ($*)"
