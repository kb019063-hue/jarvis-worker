#!/usr/bin/env python3
"""One suite of the unit tests, alone.

    python3 tools/ci/one_suite.py BINARY NAME_OR_FILE...
    python3 tools/ci/one_suite.py --self-test

`make suite SUITE=...` runs it on build/test_suite and `make asan-suite
SUITE=...` on build-asan/test_suite. NAME is the name of a suite, the word
in `TEST(...)`; a FILE of tests/suites/ stands for every suite in it. Each
is run in a process of its own. Status 0 when each one passed, 1 when one
did not, 2 when a name is no suite of the binary or nothing was named.

Why: the unit suites are one binary that runs them all, 634 of them on 30
November 2026, and it had one way to run a single suite:
`LITEBIRD_SUITE_SHARD=1/3 LITEBIRD_SUITE_CUTS=NAME,NEXT`, with the name of
the suite after it, which nobody knows without running them all once. So
an agent that wanted its own suite, or the one a job of CI had named, ran
them all, or a stretch of a hundred and more from its own onward.

How: the binary is told to begin at NAME and go on to the end
(`LITEBIRD_SUITE_SHARD=1/2 LITEBIRD_SUITE_CUTS=NAME`). It says `Running
test: X... ` before each suite and stops at a failure, so when it names a
second suite the first has passed, and the process is ended there: the
suites after it are not this command's to run. A process that ends by
itself gives its own status: the suite failed, or was the last one.
"""
import os
import re
import subprocess
import sys
import tempfile

BEGINS = re.compile(rb"Running test: ([A-Za-z0-9_]+)\.\.\. ")
A_TEST = re.compile(r"^\s*TEST\(\s*([A-Za-z0-9_]+)\s*\)", re.M)


def names_of(words):
    """The suites that the words name: a file gives every TEST in it."""
    names = []
    for word in words:
        if os.path.isfile(word):
            with open(word, encoding="utf-8", errors="replace") as file:
                found = A_TEST.findall(file.read())
            if not found:
                raise SystemExit(f"one_suite: {word} has no TEST(name) in it")
            names.extend(found)
        elif re.fullmatch(r"[A-Za-z0-9_]+", word):
            names.append(word)
        else:
            raise SystemExit(f"one_suite: {word} is neither a file nor the name of a suite "
                             "(the word in TEST(...), or a file of tests/suites/)")
    return names


def run_one(binary, name, out=sys.stdout.buffer):
    """Runs the suite NAME of BINARY and nothing after it. Returns the status."""
    env = dict(os.environ, LITEBIRD_SUITE_SHARD="1/2", LITEBIRD_SUITE_CUTS=name)
    process = subprocess.Popen([binary], env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    seen = b""
    shown = 0
    while True:
        piece = os.read(process.stdout.fileno(), 65536)
        if not piece:
            break
        seen += piece
        begun = list(BEGINS.finditer(seen))
        if len(begun) >= 2:
            # A second suite has been named: the first one passed. What the
            # second printed is not shown, and it is not let run.
            process.kill()
            process.wait()
            out.write(seen[shown:begun[1].start()])
            out.flush()
            if begun[0].group(1).decode() != name:
                out.write(f"one_suite: the binary began at {begun[0].group(1).decode()}, not at {name}\n".encode())
                return 2
            return 0
        # Everything but a last line that may be half of "Running test: ..."
        upto = seen.rfind(b"\n") + 1
        if upto > shown:
            out.write(seen[shown:upto])
            out.flush()
            shown = upto
    status = process.wait()
    out.write(seen[shown:])
    out.flush()
    if status == 0 and not BEGINS.search(seen):
        out.write(f"one_suite: the binary ran no suite when asked for {name}\n".encode())
        return 2
    if status < 0:
        out.write(f"one_suite: {name} ended on signal {-status}\n".encode())
        return 1
    return status if status in (0, 2) else 1


def main(argv):
    if len(argv) >= 2 and argv[1] == "--self-test":
        return self_test()
    if len(argv) < 3:
        print("one_suite: make suite SUITE=NAME, or SUITE=tests/suites/N-yours.cpp "
              "(make asan-suite for the sanitizer build); NAME is the word in TEST(...)")
        return 2
    binary, names = argv[1], names_of(argv[2:])
    worst = 0
    for name in names:
        status = run_one(binary, name)
        if status != 0:
            print(f"one_suite: {name}: status {status}"
                  + (" (is it the name of a suite? the word in TEST(...))" if status == 2 else ""))
        worst = max(worst, status)
        if status == 2:
            break
    if worst == 0:
        print(f"one_suite: {len(names)} suite(s) passed, each alone: {' '.join(names)}")
    return worst


FAKE = r"""#!/bin/sh
# A binary like build/test_suite: the suites a b c d in that order; `b` fails
# when FAIL_B is set, `c` dies on a signal when KILL_C is set, and a suite
# that begins after the one asked for leaves a file behind after a second.
[ "$LITEBIRD_SUITE_SHARD" = "1/2" ] || { echo "no shard"; exit 3; }
begun=0
for s in a b c d; do
    [ "$s" = "$LITEBIRD_SUITE_CUTS" ] && begun=1
    [ "$begun" = 1 ] || continue
    [ "$s" != "$LITEBIRD_SUITE_CUTS" ] && [ -n "$SLOW_AFTER" ] && { printf 'Running test: %s... ' "$s"; sleep 1; touch "$SLOW_AFTER"; }
    printf 'Running test: %s... ' "$s"
    [ "$s" = b ] && [ -n "$FAIL_B" ] && { printf 'FAILED: b: 1 is not 2\n'; exit 1; }
    [ "$s" = c ] && [ -n "$KILL_C" ] && kill -SEGV $$
    printf 'PASSED\n'
done
[ "$begun" = 1 ] || { printf 'FAILED: LITEBIRD_SUITE_CUTS names "%s", which is not a suite of this run\n' "$LITEBIRD_SUITE_CUTS"; exit 2; }
printf 'All 4 engine test suites passed.\n'
"""


def self_test():
    import io
    passed = failed = 0

    def check(what, got, wanted):
        nonlocal passed, failed
        if got == wanted:
            passed += 1
        else:
            failed += 1
            print(f"FAIL: {what}: {got!r}, not {wanted!r}")

    with tempfile.TemporaryDirectory() as directory:
        fake = os.path.join(directory, "test_suite")
        with open(fake, "w") as file:
            file.write(FAKE)
        os.chmod(fake, 0o755)
        for variable in ("FAIL_B", "KILL_C", "SLOW_AFTER"):
            os.environ.pop(variable, None)

        def run(name, **env):
            os.environ.update(env)
            out = io.BytesIO()
            try:
                return run_one(fake, name, out), out.getvalue().decode()
            finally:
                for variable in env:
                    os.environ.pop(variable, None)

        status, text = run("a")
        check("a suite that passes: status", status, 0)
        check("a suite that passes: what is shown", text, "Running test: a... PASSED\n")
        status, text = run("d")
        check("the last suite ends the run itself: status", status, 0)
        check("the last suite: the summary is shown", "All 4 engine test suites passed." in text, True)
        status, text = run("b", FAIL_B="1")
        check("a suite that fails: status", status, 1)
        check("a suite that fails: what it said is shown", "FAILED: b: 1 is not 2" in text, True)
        status, text = run("a", FAIL_B="1")
        check("the suite after it fails, and that is not this one's failure", status, 0)
        status, text = run("c", KILL_C="1")
        check("a suite that dies on a signal: status", status, 1)
        check("a suite that dies on a signal: said", "ended on signal 11" in text, True)
        status, text = run("nothing_of_the_kind")
        check("a name that is no suite: status", status, 2)
        check("a name that is no suite: the binary's words are shown", "which is not a suite of this run" in text, True)
        left = os.path.join(directory, "left")
        status, text = run("b", SLOW_AFTER=left)
        check("the suite after it is not let run: status", status, 0)
        check("the suite after it is not let run: shown", text, "Running test: b... PASSED\n")
        import time
        time.sleep(1.3)
        check("the suite after it is not let run: it left nothing", os.path.exists(left), False)

        source = os.path.join(directory, "700-mine.cpp")
        with open(source, "w") as file:
            file.write("// TEST(not_this) in a comment is no suite\n"
                       "TEST(first_of_mine) {\n}\n  TEST( second_of_mine ) {\n}\nstatic void helper() { /* TEST(x) */ }\n")
        check("a file gives its suites", names_of([source, "a"]), ["first_of_mine", "second_of_mine", "a"])
        try:
            names_of(["tests/suites/no-such-file.cpp"])
            check("a word that is no file and no name", "accepted", "refused")
        except SystemExit as stop:
            check("a word that is no file and no name", "neither a file nor the name" in str(stop), True)
        empty = os.path.join(directory, "empty.cpp")
        open(empty, "w").close()
        try:
            names_of([empty])
            check("a file with no suite", "accepted", "refused")
        except SystemExit as stop:
            check("a file with no suite", "has no TEST(name)" in str(stop), True)
    print(f"one_suite self-test: {passed} of {passed + failed} pass")
    return 0 if failed == 0 else 1


if __name__ == "__main__":
    sys.exit(main(sys.argv))
