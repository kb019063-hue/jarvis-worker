# Finding 1649: nothing compared the source list with the source tree

## What was missing

`Makefile` names the engine's objects in one hand-maintained `SRCS` block, and the tree
holds 142 `.cpp` files under `src/`. No check in the repository asked whether the two
agreed. Not `make check-numbers`, which is trusted with every published figure; not
`check_docs.py`, not `check_suites.py`, not `check_ci_parts.py` — which does exactly this
kind of job for one list, the nine parts of the sanitizer run against the jobs that run
them — and not CI. `grep -rn SRCS AGENTS.md docs/rules/` returned nothing: the requirement
was not a rule anyone could read, only a habit visible in neighbouring pull requests.

## What that costs, in the two directions

**A file built by nobody.** A new `src/x.cpp` with no `SRCS` line compiles for its author —
their own tests and tools pull it in — and is absent from every other binary. There is no
error, no warning, and no failing test. The engine simply does not contain the code, and
the next person to wonder why starts from the assumption that it is there.

**Six lines lost to a conflict resolution.** This happened. #1457 took `Makefile` from an
older commit while resolving a shared-file conflict, which silently reverted six
`src/*.cpp` entries other agents had added since the branch point. CI lot 52141293196
failed, and the linker's answer was a block of undefined symbols naming no file and
pointing at nothing near `SRCS`. Diagnosing it meant diffing the Makefile against
`origin/main` by hand. The sandbox had meanwhile passed `make wpt` against a binary older
than the checkout, so nothing local suggested the tree was broken.

Both failures share one shape: **the list and the thing it lists drift apart, and the
first symptom appears far from the cause** — at link time, or never.

## The finding is the pattern, not the Makefile

Every hand-maintained inventory in a repository is exposed this way, and this repository
already knows it. `check_suites.py` guards the suite list, `check_rows.py` guards the task
table, `next_ids.py` guards the number allocator, `check_numbers.py` refuses a published
figure that disagrees with the tree it claims to describe. The principle is written in
`docs/rules/files.md` — counted things are derived where they are checked. `SRCS` was the
large exception: 142 entries, edited by hand, checked by nothing.

So `tools/ci/check_srcs.py` asks the three questions the drift produces — `NOT BUILT`,
`NOT ON DISK`, `LISTED TWICE` — and gets one design detail right that decides whether the
guard is trusted: the exception for files built by a rule of their own is **derived from
the Makefile**, not a hardcoded name. `src/main.cpp` is not in `SRCS`, and the day the next
special object appears, an exception list would call it a fault and someone would silence
the guard instead of fixing it. A comment that merely mentions a path does not count as a
rule, and that is a self-test case.

## Evidence, not assertion

Six names were deleted from the real Makefile's `SRCS` and offered to the finished guard.
It reported all six by name — `src/net/AbortController.cpp`,
`src/net/ContentSecurityPolicy.cpp`, `src/shell/BrowserShell.cpp`,
`src/shell/WebBrowserServer.cpp`, `src/text/Bidi.cpp`, `src/text/BidiTables.cpp` — in one
second, which is the exact incident, reproduced and caught. `--self-test` is 9/9 over fixed
trees; on the real tree `make check-srcs` reports 142 sources and 0 problems.

## Still open

The same argument applies to `STRING_STRESS_SRCS` and the other named lists in the Makefile,
to the `tests/` tree, and to any inventory a person edits by hand. The guard covers the one
that cost a landing session its time.
