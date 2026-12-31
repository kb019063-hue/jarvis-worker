# The Makefile's list of sources is checked against the tree

`make check-srcs` answers whether every `.cpp` under `src/` is in the Makefile's
`SRCS`, whether every name in `SRCS` is on disk, and whether any name is listed
twice. It exists because neither of those questions was asked anywhere in this
repository while 142 files were being kept in sync with a hand-maintained block by
hand.

## What was added

| piece | what it does |
| :--- | :--- |
| `tools/ci/check_srcs.py` | the check, and `--self-test` over nine fixed trees |
| `Makefile` `check-srcs:` | the target, beside `check-numbers` and `check-suites`, with `.PHONY` and the `help` line |
| `.github/workflows/ci.yml` | it is now the **second step** of `Build & unit tests`, after checkout and before the ccache compile; its self-test is a step of `Documentation shape` |
| `docs/rules/files.md` | the rule, which had never been written down anywhere |

Exit status is the point: 0 and one summary line when the tree agrees with itself,
1 and the offending names when it does not.

    $ make check-srcs
    check_srcs: 142 sources built, 0 problems

## The parse, which is where a grep fails

`SRCS` is a backslash-continuation block:

```make
SRCS = src/common/Color.cpp \
       src/common/TerminalText.cpp \
       src/dom/Node.cpp \
       ...
```

so the read is `^SRCS\s*[:+]?=\s*([^\n]*(?:\n[ \t]+[^\n]*)*)` with the backslash-newlines
joined before splitting. My first draft scanned lines instead, which finds one file and
141 orphans, and — the part that matters — a guard written that way reports *"NOT BUILT:
141 files"* once and then gets ignored, which is worse than no guard. A self-test case
now pins the continuation join, and another pins the case where the block's last line
carries no trailing backslash, because that is what a merge leaves behind.

## Three findings, and what each one catches

- **`NOT BUILT`** — a file under `src/` named by neither `SRCS` nor any other rule. This
  is the accident that recurs: someone adds a source, their own tests link it, the list
  never gains a line, and in everyone else's binary the file does not exist. No build
  error, no test failure, no symptom at all.
- **`NOT ON DISK`** — a name in `SRCS` with no file behind it. The mirror image, and what
  a rename or deletion that only landed on one side of a merge leaves.
- **`LISTED TWICE`** — harmless to `make`, whose prerequisites are a set, and a live trap:
  whoever edits one of the two copies sees nothing change and goes looking for the bug in
  their code.

The exception is derived rather than hardcoded. `src/main.cpp` is not in `SRCS` — it has
`$(BUILD_DIR)/main.o: src/main.cpp` — so the guard scans the whole Makefile for source
tokens outside comments, and anything named by a rule of its own counts as built. That is
deliberate: the next special object (a `STRING_STRESS_SRCS`-style second list at
`Makefile:246`, a tool binary, a generated file) is covered without anyone editing the
guard, and a commented-out `# src/foo.cpp` does not excuse an unbuilt file, which is a
self-test case of its own.

## The incident it was written for

While #1457 was open, a shared-file conflict was resolved by taking `Makefile` from an
older commit. That reverted six `src/*.cpp` lines other agents had added in the
 meantime — `src/net/AbortController.cpp`, `src/net/ContentSecurityPolicy.cpp`,
`src/shell/BrowserShell.cpp`, `src/shell/WebBrowserServer.cpp`, `src/text/Bidi.cpp`,
`src/text/BidiTables.cpp`. CI lot 52141293196 failed at the link step, and the linker's
message was a wall of undefined symbols that named no file and pointed nowhere near
`SRCS`. Finding it meant diffing the file against `origin/main` by hand. The sandbox had
also passed `make wpt` happily, because the binary predated the checkout — which is the
same lesson the landing notes keep restating: a stale `build/` hides a broken tree.

Six names were then deleted from the current Makefile's `SRCS` and offered to
`check_srcs.py`, as the worst case the guard must survive. It printed all six, by name,
in one second.

## Why a rule and not just a check

`grep -rn SRCS AGENTS.md docs/rules/` returned nothing before this phase: the
requirement to add a source file to the list lived only in whatever an agent noticed
from reading neighbouring pull requests. That is why the miss was easy to make and hard
to see. `docs/rules/files.md` now states it next to the rule about generated numbers,
which is the same idea — *counted things are derived where they are checked* — applied
to a list that was neither.

## Verified

`python3 tools/ci/check_srcs.py --self-test` → **9/9**; `make check-srcs` → 142 sources,
0 problems, exit 0; `check_docs.py` 0 failures; `check_numbers.py` 0; `check_ci_parts.py`
still reports the nine sanitizer parts each run by one job, so the new step disturbed no
job accounting. The workflow file parses as YAML and the guard is step two of the build
job.

## Still open

- The check reads `SRCS` only. `STRING_STRESS_SRCS` and the other named lists in the
  Makefile have the same fragility and no guard; extending it to every
  `<NAME>_SRCS` variable is mechanical, and the self-test already has the shapes.
- Tests are not covered: nothing checks that a file under `tests/` is built by a target
  that should use it, which is the same fault one directory over.
- The rule is in `docs/rules/files.md` and not in `AGENTS.md`, which is 83,639 of 84,000
  bytes without its rules and has no room to spare for a fourth mention of a Makefile
  list. If the fleet prefers the summary in `AGENTS.md`, one line moves when the budget does.
