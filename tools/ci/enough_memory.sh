#!/bin/sh
# Is this machine big enough for a check that sandboxes have been lost to?
#
#   sh tools/ci/enough_memory.sh TARGET "why it wants more than a small machine has"
#   sh tools/ci/enough_memory.sh --self-test
#
# 0 on a machine with 8 GB or more, on CI's (GITHUB_ACTIONS is set there),
# when the machine's memory cannot be read, and when HERE_ALL_THE_SAME is
# set; 1, with what to do instead, on a smaller machine. The Makefile asks it
# before `asan`, `asan-unit` and `deep`, and before the one compiler of the
# unit suites in a build with a sanitizer (TEST_OBJ).
#
# An agent's sandbox has 3.9 GB and no swap. The unit suites in the sanitizer
# build want more. To compile, with CI's flags: that one compiler held 2.8
# GB after 116 seconds on 30 November 2026, alone in a sandbox, when it
# reached the limit it had been given, and it was not done; with `-O0 -g0`
# it was done in 71 seconds and had held 1.8 GB, which is what `make
# asan-suite` does and is not refused (the Makefile, at TEST_OBJ). To
# run: tests/test_suite.cpp says at give_memory_back() that the
# process had 3.8 GB by the last of the large suites and was killed there,
# and on 30 November 2026 a run had reached 3.8 GB again, in the suite
# deep_nesting_never_exhausts_the_native_stack, when #601's agent stopped
# it. `make deep`
# runs as many pages at a time as there are cores and ends one when it holds
# 2 GB (tools/fuzz/deep_pages.py, --jobs and --memory-mb): two of them are
# all a sandbox has. Two sandboxes have stopped answering for good ("Failed to
# reconnect E2B workspace"), the second with the work of #554 in it, not
# pushed; the person found that both agents had run these checks there.
#
# AGENTS.md told every agent to run both before a push until that day, and
# has said since 01:41 UTC that they are CI's. The rule alone does not reach
# a chat that is at work: it read the old words when its task began. At
# 01:54 #601's agent wrote that its run had been stopped at 3.8 GB, and at
# 01:58 #602's that thirty minutes of `make -j1 asan` had not got through
# compiling. The command a chat types does reach it, from the next time it
# merges main.
#
# MEMINFO and SMALL_MACHINE_KB are for trying it: another file to read, and
# another size.

if [ "${1:-}" = "--self-test" ]; then
    dir="$(mktemp -d)"; trap 'rm -rf "$dir"' EXIT
    printf 'MemTotal:        4034452 kB\nMemFree:  1 kB\n' > "$dir/small"
    printf 'MemTotal:       16374748 kB\n' > "$dir/large"
    printf 'MemTotal:        7999999 kB\n' > "$dir/under"
    printf 'MemTotal:        8000000 kB\n' > "$dir/just"
    printf 'nothing of use\n' > "$dir/odd"
    pass=0; fail=0
    try() {  # try WHAT WANTED-STATUS [VAR=VALUE]... : the rest is the environment
        what="$1"; wanted="$2"; shift 2
        out="$(env -u GITHUB_ACTIONS -u HERE_ALL_THE_SAME -u SMALL_MACHINE_KB "$@" sh "$0" deep "it wants more." 2>&1)"; got=$?
        if [ "$got" = "$wanted" ]; then pass=$((pass + 1)); else fail=$((fail + 1)); echo "FAIL: $what: status $got, not $wanted: $out"; fi
    }
    try "a sandbox is told no" 1 MEMINFO="$dir/small"
    try "CI's machine runs it" 0 MEMINFO="$dir/large"
    try "one kB under the size is told no" 1 MEMINFO="$dir/under"
    try "the size itself runs it" 0 MEMINFO="$dir/just"
    try "memory that cannot be read: it runs" 0 MEMINFO="$dir/absent"
    try "a file that does not say: it runs" 0 MEMINFO="$dir/odd"
    try "CI runs it whatever its machine is" 0 MEMINFO="$dir/small" GITHUB_ACTIONS=true
    try "the person's word runs it" 0 MEMINFO="$dir/small" HERE_ALL_THE_SAME=1
    try "an empty word is no word" 1 MEMINFO="$dir/small" HERE_ALL_THE_SAME=
    try "another size can be asked for" 1 MEMINFO="$dir/large" SMALL_MACHINE_KB=32000000
    out="$(env -u GITHUB_ACTIONS -u HERE_ALL_THE_SAME MEMINFO="$dir/small" sh "$0" asan-unit "it wants more." 2>&1)"
    for words in "make asan-unit is not run here" "3.8 GB" "it wants more." "make -j2 asan-suite SUITE=" "after a" "HERE_ALL_THE_SAME=1"; do
        case "$out" in
            *"$words"*) pass=$((pass + 1)) ;;
            *) fail=$((fail + 1)); echo "FAIL: what it says has no \"$words\": $out" ;;
        esac
    done
    echo "enough_memory self-test: $pass of $((pass + fail)) pass"
    [ "$fail" = 0 ]; exit
fi

target="${1:-this}"
why="${2:-it wants more memory than a small machine has.}"
[ -n "${GITHUB_ACTIONS:-}" ] && exit 0
[ -n "${HERE_ALL_THE_SAME:-}" ] && exit 0
kb="$(awk '/^MemTotal:/ { print $2; exit }' "${MEMINFO:-/proc/meminfo}" 2>/dev/null)"
case "$kb" in ''|*[!0-9]*) exit 0 ;; esac
[ "$kb" -ge "${SMALL_MACHINE_KB:-8000000}" ] && exit 0
gb="$((kb / 1048576)).$((kb % 1048576 * 10 / 1048576))"
cat <<MSG
make $target is not run here: this machine has $gb GB, and $why
Two sandboxes stopped answering for good after these checks had run in them,
the second with work in it that was not pushed.
CI runs it before every merge: in the lot while a watch is on, and on your own
head when \`python3 tools/ci/check_pr.py merge N\` starts every job.
Here, of the sanitizer build's unit suites: your own suite alone, after a
push, and in this way, which compiles them as a sandbox has the memory for:
    make -j2 asan-suite SUITE=tests/suites/N-yours.cpp
(AGENTS.md, "What done means". \`make $target HERE_ALL_THE_SAME=1\` runs it
all the same, on a machine that may be lost.)
MSG
exit 1
