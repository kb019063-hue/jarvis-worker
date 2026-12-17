#!/bin/bash
# Run a command while the build queue stands still:
#
#   tools/watch/quiet.sh COMMAND [ARGUMENTS]
#
# tools/watch/alone.sh and everything under it (make, the compilers) are
# stopped with SIGSTOP, the command runs, and they go on. A time measured
# beside a build on a machine of two cores is noise (14 December 2026:
# #975's rows differed by half from run to run until the queue stood).
set -u
all=""
walk() { local p; for p in "$@"; do all="$all $p"; walk $(pgrep -P "$p"); done; }
stop() { all=""; walk $(pgrep -f 'tools/watch/alone\.sh'); [ -n "$all" ] && kill -STOP $all 2> /dev/null; }
stop; stop   # twice: a child started between the walk and the signal
trap '[ -n "$all" ] && kill -CONT $all 2> /dev/null' EXIT
"$@"
