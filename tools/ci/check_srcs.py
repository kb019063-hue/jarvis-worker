#!/usr/bin/env python3
"""Every `.cpp` in the tree is built, and built exactly once.

    python3 tools/ci/check_srcs.py               # the count and any problem; exit 1 on a problem
    python3 tools/ci/check_srcs.py --quiet       # only the problems, no summary line
    python3 tools/ci/check_srcs.py --self-test   # nine fixed trees; no build, no network

Why this exists. `Makefile` names the engine's sources in one hand-maintained
block:

    SRCS = src/common/Color.cpp \
           src/common/TerminalText.cpp \
           ...

and nothing anywhere compared that list with the directory it describes. Not
`AGENTS.md`, not `docs/rules/`, not `make check-numbers`, not CI. So two ordinary
mistakes pass every check in the repository until the link step:

  * a source file added to `src/` and never added to `SRCS`, which builds and runs
    perfectly for whoever wrote it because their own tests link against their own
    objects, and quietly does nothing in anyone else's binary; and
  * a merge that takes one side of `Makefile` whole and thereby loses lines another
    agent had added since the branch point.

The second one happened on this repository. A pull request resolved a shared-file
conflict with `git checkout <older-commit> -- Makefile`, which dropped six
`src/*.cpp` entries; CI lot 52141293196 died in the linker with an error naming
none of the six and pointing nowhere near `SRCS`. `make` reports a missing object
as an undefined symbol, and an undefined symbol does not say "this file is not in
the list".

What it reports.

  NOT BUILT      a file under `src/` that neither `SRCS` nor any other rule in the
                 Makefile names. The exception is derived, not hardcoded: a source
                 built by its own rule (`src/main.cpp` has `$(BUILD_DIR)/main.o:
                 src/main.cpp`) is built, and a future special object is too.
  NOT ON DISK    a name in `SRCS` with no file behind it, which is what a bad merge
                 leaves when the file was renamed or deleted on the other side.
  LISTED TWICE   a name appearing twice in `SRCS`. Harmless to `make`, whose
                 prerequisites are a set, and a trap for whoever edits one copy and
                 watches nothing change.

Parsing notes, because a grep gets this wrong. The block is continuation-driven:
`SRCS = a.cpp \` then indented lines. Joining the backslash-newlines before
splitting is what makes it 142 names rather than 1 plus 141 orphans. Comment lines
are excluded from the "named by some other rule" scan, so a `# src/foo.cpp` left in
a comment does not excuse a file that is genuinely unbuilt. And `SRCS` is read as
the build list only: `STRING_STRESS_SRCS` and friends are separate lists with
separate jobs, and this check is about the binary everybody runs.
"""

from __future__ import annotations

import re
import sys
from collections import Counter
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]

# `SRCS = a.cpp \` / `SRCS := a.cpp` / `SRCS += a.cpp`, plus its indented
# continuation lines. A continuation line is one that starts with whitespace, so
# the `## comment` lines between blocks and the next rule are not swallowed.
SRCS_RE = re.compile(r"^SRCS\s*[:+]?=\s*([^\n]*(?:\n[ \t]+[^\n]*)*)", re.M)
SOURCE_TOKEN_RE = re.compile(r"src/[\w./-]+\.cpp")


def srcs_list(makefile: str) -> list[str]:
    """The names in the SRCS block, in order, with continuations joined."""
    match = SRCS_RE.search(makefile)
    if match is None:
        return []
    joined = match.group(1).replace("\\\n", " ")
    return [token for token in joined.split() if token.endswith(".cpp")]


def named_elsewhere(makefile: str) -> set[str]:
    """Sources some other line of the Makefile names, comment lines excepted.

    This is what makes `src/main.cpp` legal without an exception list: its object
    has a rule of its own, and the rule mentions the source."""
    span = SRCS_RE.search(makefile)
    rest = makefile if span is None else makefile[:span.start()] + makefile[span.end():]
    found: set[str] = set()
    for line in rest.splitlines():
        stripped = line.strip()
        if not stripped or stripped.startswith("#"):
            continue
        found.update(SOURCE_TOKEN_RE.findall(stripped.split("#", 1)[0]))
    return found


def examine(makefile: str, disk: list[str]) -> tuple[list[str], int]:
    """(problem lines, sources built). Pure, so the self-test needs no filesystem."""
    listed = srcs_list(makefile)
    covered = set(listed) | named_elsewhere(makefile)
    problems: list[str] = []
    for source in sorted(set(disk) - covered):
        problems.append(f"NOT BUILT     {source}")
    for name in listed:
        if name not in disk:
            problems.append(f"NOT ON DISK   {name}")
    for name, count in sorted(Counter(listed).items()):
        if count > 1:
            problems.append(f"LISTED TWICE  {name} ({count} times in SRCS)")
    # A dropped continuation join shows up as one name only; say so directly,
    # because every other symptom of that bug looks like an unbuilt tree.
    if disk and len(listed) < 2 and "SRCS" in makefile:
        problems.append("NOT PARSED    SRCS has a block and reads as fewer than two sources")
    return problems, len(set(listed) & set(disk) | (set(disk) & named_elsewhere(makefile)))


def report(quiet: bool = False) -> int:
    makefile = (ROOT / "Makefile").read_text(encoding="utf-8", errors="replace")
    disk = sorted(str(p.relative_to(ROOT)) for p in (ROOT / "src").rglob("*.cpp"))
    problems, built = examine(makefile, disk)
    if problems:
        print(f"check_srcs: {len(problems)} problem(s) in the source list "
              f"({len(disk)} files under src/, {built} built):")
        for line in problems:
            print("  " + line)
        print("Every source of the engine belongs in `SRCS =` in Makefile, unless it is "
              "named by a rule of its own there.")
        return 1
    if not quiet:
        print(f"check_srcs: {len(disk)} sources built, 0 problems")
    return 0


# --- self-test ----------------------------------------------------------------------

CLEAN = """
OBJS = $(SRCS:.cpp=.o)
SRCS = src/a/One.cpp \\
       src/a/Two.cpp
all: $(OBJS)
"""


def case(name: str, makefile: str, disk: list[str], want: list[str]) -> bool:
    problems, built = examine(makefile, disk)
    marks = [p.split("  ")[0].strip() for p in problems]
    ok = all(any(w in p for p in problems) for w in want) and len(problems) == len(want)
    print(f"  {'ok  ' if ok else 'FAIL'}  {name:44s} built={built} {marks or ''}")
    return ok


def self_test() -> int:
    print("check_srcs --self-test")
    good = []
    # 1. a tree where everything is listed
    good.append(case("clean list reports nothing",
                     CLEAN, ["src/a/One.cpp", "src/a/Two.cpp"], []))
    # 2. a file on disk that the list lost -- the incident this exists for
    good.append(case("file on disk, missing from SRCS",
                     CLEAN, ["src/a/One.cpp", "src/a/Two.cpp", "src/a/New.cpp"],
                     ["NOT BUILT"]))
    # 3. a name in the list with no file behind it
    good.append(case("SRCS names a file that is gone",
                     CLEAN, ["src/a/One.cpp"], ["NOT ON DISK"]))
    # 4. the same name twice
    good.append(case("listed twice",
                     CLEAN.replace("src/a/Two.cpp", "src/a/Two.cpp \\\n       src/a/Two.cpp"),
                     ["src/a/One.cpp", "src/a/Two.cpp"], ["LISTED TWICE"]))
    # 5. a source built by its own rule rather than by SRCS (the main.cpp shape)
    good.append(case("own rule is not a fault",
                     CLEAN + "\n$(BUILD)/main.o: src/a/Three.cpp\n\tg++ -c $< -o $@\n",
                     ["src/a/One.cpp", "src/a/Two.cpp", "src/a/Three.cpp"], []))
    # 6. a comment that mentions a file does not make it built
    good.append(case("a comment is not a rule",
                     CLEAN + "\n# src/a/Three.cpp used to be built here\n",
                     ["src/a/One.cpp", "src/a/Two.cpp", "src/a/Three.cpp"],
                     ["NOT BUILT"]))
    # 7. the block's last line carries no backslash, as the real Makefile's does
    good.append(case("last line without a backslash",
                     "SRCS = src/a/One.cpp \\\n       src/a/Two.cpp\n\nall:\n",
                     ["src/a/One.cpp", "src/a/Two.cpp"], []))
    # 8. a colon-equals or appending form is still the same block
    good.append(case("SRCS := form",
                     CLEAN.replace("SRCS = ", "SRCS := "),
                     ["src/a/One.cpp", "src/a/Two.cpp"], []))
    # 9. the real Makefile parses to many more than one name
    real = (ROOT / "Makefile").read_text(encoding="utf-8", errors="replace")
    n = len(srcs_list(real))
    ok = n > 100
    print(f"  {'ok  ' if ok else 'FAIL'}  {'the real Makefile parses to sources':44s} n={n}")
    good.append(ok)
    failed = good.count(False)
    print(f"check_srcs --self-test: {len(good) - failed}/{len(good)} checks pass")
    return 1 if failed else 0


def main(argv: list[str]) -> int:
    arguments = argv[1:]
    if arguments == ["--self-test"]:
        return self_test()
    if arguments in ([], ["--quiet"]):
        return report(quiet="--quiet" in arguments)
    sys.exit(__doc__)


if __name__ == "__main__":
    sys.exit(main(sys.argv))
