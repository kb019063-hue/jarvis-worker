#!/usr/bin/env python3
"""Checks the shape of ARCHITECTURE.md and AUDIT.md.

Why this exists
---------------
`AGENTS.md` asks an agent to add a block of its own and not re-wrap what is
there. That rule keeps two agents from colliding, and it also means nothing is
ever deleted, reordered or moved: `ARCHITECTURE.md` reached 408 KB, 84% of it
phase write-ups, and `AUDIT.md` 282 KB with 53 of its 61 findings resolved. A
rule written in prose does not stop that. A check that fails does.

Three things are checked.

size
    Neither document may grow past a budget. The budgets sit above what the
    files are today, so this passes now and fails on growth; they are meant to
    come down as the migration to `docs/` proceeds, not up.

drift
    No new `## Phase NN` heading may be added to `ARCHITECTURE.md`, and no new
    `## NN.` finding to `AUDIT.md`. New write-ups go in `docs/`
    (`docs/README.md` says where). The check compares a base ref with the
    working tree, so an uncommitted edit fails here as well as a committed one
    on a branch; it is skipped, with a note, when no base ref can be resolved
    — which is the case in a checkout that did not fetch one.

kept
    `AGENTS.md` has what the base has: the rows of "Open tasks" and the lines
    of the rules (MAY_LOSE_ROWS, MAY_LOSE_LINES, below). A pull request that
    wrote the file from an old or a cut copy fails here; nothing else read
    the file for what was no longer in it.

    python3 tools/ci/check_docs.py
    python3 tools/ci/check_docs.py --base origin/main
    python3 tools/ci/check_docs.py --base origin/main --kept TREE
                                   only "kept", for the AGENTS.md of a tree
                                   or a commit (the landing session asks it
                                   of `git merge-tree --write-tree`, before
                                   a pull request goes into a lot)

It exits 0 when every check passes and 1 when any fails.
"""

from __future__ import annotations

import argparse
import collections
import os
import re
import subprocess
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import check_rows  # noqa: E402  (the rows of "Open tasks": tools/ci/check_rows.py)

ROOT = Path(__file__).resolve().parent.parent.parent

# Ceilings in bytes. Lowered as sections move to docs/, never raised to let a
# pull request pass — the same rule as a scoreboard floor in CI.
BUDGETS: dict[str, int] = {
    # Set after the migration moved 46 phase write-ups out of ARCHITECTURE.md
    # (435 KB -> 71 KB) and 56 resolved findings out of AUDIT.md (296 KB ->
    # 37 KB). The headroom now is for the documents describing *more*, not for
    # a log growing again; a write-up goes in docs/ instead.
    "ARCHITECTURE.md": 120_000,   # 71 KB today
    "AUDIT.md": 80_000,           # 37 KB today
}

# AGENTS.md, without the rows of "Open tasks" whose text is still in the
# table. Every agent reads the file before every task, and the reader of
# files gives back 256,000 bytes of one and leaves the middle out: on 30
# November 2026 it was 389 KB, 270 of them the rows. The rows' text went to
# docs/tasks/ that day (tools/ci/check_rows.py --split), each row when no
# open pull request held it; the ones that wait are not counted here, so
# that this number is the rules and the list, and says the same whichever
# pull requests happen to be open. 132 KB that day.
# 29 December 2026: raised from 80,000 on the person's word for #1590, which
# strikes the eight audited-done rows of docs/tasks/1574 and its own row:
# 79,967 without the waiting rows before, 81,293 after, so
# 82,000 leaves 707. The struck rows awaiting the landing
# session's move (5,570 bytes of them on the day) return the room when they go.
# Later the same day: raised again on the person's word, agents being
# blocked from adding to AGENTS.md at 80,866 / 82,000 bytes (its rules
# 38,676 / 40,000): 84,000 and 42,000 leave the same sort of room.
AGENTS_BUDGET = 84_000

# The rules of AGENTS.md: everything above the table "Open tasks". Until 30
# November 2026 each rule stood there with what had happened to bring it
# about, the pull requests, the hours and the measurements: 121 KB, which
# every agent read before every task. That day the person said "Shrink the
# rules": each section went to a file of docs/rules/ line for line, and what
# stayed is the rule, in a sentence or two, under the same heading and the
# same point's number (34 KB). The budget is what keeps it so. A new rule is a
# sentence here and its story in the file (docs/rules/README.md); a pull
# request that takes the rules over the budget fails, and one that finds them
# over it and does not add to them is told and passes.
RULES = "docs/rules"
RULES_BUDGET = 42_000  # raised with AGENTS_BUDGET, 29 December 2026 (above)

# A heading that, added, means a write-up went into the wrong place.
DRIFT: dict[str, re.Pattern[str]] = {
    "ARCHITECTURE.md": re.compile(r"^##\s+Phase\s+\d+\b", re.IGNORECASE),
    "AUDIT.md": re.compile(r"^##\s+\d+\."),
}

# A line of the list "Resolved findings" at the end of AUDIT.md. The list has
# the findings that were moved out of that document and some that were added
# by hand since; every new line went to its end, so two pull requests that
# each added one were in conflict there (#254 and #281 against #285, on 23
# November 2026). The file in docs/findings/ is the entry; the list gets no
# more (AGENTS.md, "The files every pull request changes", point 3).
LISTED_FINDING = re.compile(r"^- \*\*Finding \d+\*\* — \[")


# What a pull request may take out of AGENTS.md before this fails. A pull
# request rewrites its own row of "Open tasks" (one line out, one in) and now
# and then a paragraph it is about; nobody takes a row out, a finished task's
# row is struck through and stays. (Until the end of a watch: then the
# landing session moves the struck rows to docs/tasks-done.md, since 29
# November 2026, and a row that stands there has not been lost.)
#
# On 26 November 2026 #452 came back, after it had been sent back for 109
# lines of the same, with a copy of the file from the afternoon before, cut
# off after line 1442, on top of that morning's `main`: 206 lines were not in
# it, 58 of the 86 rows of the table and six passages the rules had gained
# since. It merged cleanly. Every check that read the file said ok:
# an empty row stood between the 28 rows that were left. The `#include` lines
# of its suite file were all that kept its run from passing (with them out,
# every step of "Documentation shape" passed on that tree), and a pull
# request whose run has passed is merged as it is.
#
# If lines are meant to go (a section rewritten, the table tidied), that is a
# pull request of its own, and it changes these two numbers for itself, with
# the reason here, and the next one puts them back.
# What is taken out is now said, not merely tolerated: `check_kept` prints a WARN
# naming the count and the first line when some are gone and the number is inside
# MAY_LOSE_LINES (30 December 2026, finding 1685: an agent cutting one sentence of
# the rules with `sed` read the bare ok as the guarantee its words describe).
MAY_LOSE_ROWS = 2
MAY_LOSE_LINES = 40


def rows_of(lines: list[str]) -> list[str]:
    """The rows of "Open tasks", the empty ones left out."""
    lines, _ = check_rows.mended(lines)
    span = check_rows.table_span(lines)
    if span is None:
        return []
    return [line for line in lines[span[0]:span[1]] if not check_rows.is_empty_row(line)]


def gone_lines(base_text: str, here_text: str, base_rules: str = "", here_rules: str = "") -> list[str]:
    """The lines of the base's AGENTS.md and docs/rules/ that stand nowhere in this
    copy: what `lost` weighs against MAY_LOSE_LINES, and what `check_kept` prints
    when the weight is inside it. (30 December 2026: a `sed` edit of the rules cut
    #1555's sentence about a moved head leaving its lot in two and lost its tail,
    and the check said only "it has the rows and the lines of origin/main" —
    finding 1685. The tolerance is #452's and stays; a count of 0 was what was
    missing, because the ok was read as the guarantee its words describe.)"""
    there = collections.Counter(here_text.split("\n"))
    there.update(here_rules.split("\n"))
    gone: list[str] = []
    for line in base_text.split("\n") + base_rules.split("\n"):
        if line.startswith("|") or not line.strip():
            continue  # the table is counted in rows; a blank line is nobody's
        if there[line] > 0:
            there[line] -= 1
        else:
            gone.append(line)
    return gone


def lost(base_text: str, here_text: str, done_text: str = "", base_rules: str = "", here_rules: str = "") -> list[str]:
    """What an AGENTS.md has lost of the one on the base, as the lines to
    print under FAIL; none when it has kept it. A line counts as kept when it
    stands anywhere in the file, so a passage that moved has lost nothing;
    and so does a row of the table that stands in `done_text`, the file the
    finished rows are moved to (docs/tasks-done.md).

    `base_rules` and `here_rules` are the files of docs/rules/ on the base
    and here, one after the other. A line of the rules that stands there has
    not been lost either (30 November 2026: the rules at length went there),
    and what the base has there is held like the rules themselves: a file of
    docs/rules/ cut short is a part of the rules gone."""
    base, here = base_text.split("\n"), here_text.split("\n")
    problems: list[str] = []
    rows_base, rows_here = rows_of(base), rows_of(here)
    titles = {check_rows.title_of(row) for row in rows_here}
    moved = {check_rows.title_of(line) for line in done_text.split("\n") if line.startswith("|")} - {None}
    moved_out = sum(1 for row in rows_base if check_rows.title_of(row) not in titles and check_rows.title_of(row) in moved)
    if len(rows_here) + moved_out < len(rows_base) - MAY_LOSE_ROWS:
        titles |= moved
        gone = [check_rows.title_of(row) or row[2:60] for row in rows_base if check_rows.title_of(row) not in titles]
        which = f': "{gone[0][:60]}"' + (f" and {len(gone) - 1} more" if len(gone) > 1 else "") if gone else ""
        problems.append(f"\"Open tasks\" has {len(rows_base)} rows on the base and {len(rows_here)} here{which}")
    gone = gone_lines(base_text, here_text, base_rules, here_rules)
    if len(gone) > MAY_LOSE_LINES:
        problems.append(f"{len(gone)} lines of the base outside the table are not here, nor in {RULES}/, the first: "
                        f"\"{gone[0].strip()[:70]}\"")
    return problems


def rules_of(lines: list[str]) -> list[str]:
    """The rules of an AGENTS.md: its lines above the heading of the table."""
    for at, line in enumerate(lines):
        if line.strip() == check_rows.HEADING:
            return lines[:at]
    return lines


def rules_weight(here: list[str], base: list[str] | None) -> tuple[str, str]:
    """(ok, WARN or FAIL; what to say) of the rules' budget."""
    size = len("\n".join(rules_of(here)).encode())
    if size <= RULES_BUDGET:
        return "ok", f"its rules are {size:,} / {RULES_BUDGET:,} bytes ({RULES_BUDGET - size:,} left)"
    over = (f"its rules, everything above \"{check_rows.HEADING.lstrip('# ')}\", are {size:,} bytes, over the {RULES_BUDGET:,} they may "
            f"weigh by {size - RULES_BUDGET:,}")
    grew = size - len("\n".join(rules_of(base)).encode()) if base is not None else None
    if grew is not None and grew > 0:
        return "FAIL", (f"{over}, and this pull request adds {grew:,}. Every agent reads them before every task: a rule "
                        f"is a sentence or two there, and what happened goes into the file of its section in {RULES}/ "
                        f"({RULES}/README.md)")
    return "WARN", over + (", but this pull request does not add to them" if grew is not None else "")


def rules_at(ref: str | None) -> str:
    """The files of docs/rules/, one after the other: at a commit or tree, or
    in the working tree when `ref` is None. Empty when there are none."""
    if ref is None:
        folder = ROOT / RULES
        return "\n".join(path.read_text(encoding="utf-8") for path in sorted(folder.glob("*.md"))) if folder.is_dir() else ""
    listing = _git("ls-tree", "-r", "--name-only", ref, RULES)
    names = [name for name in listing.stdout.splitlines() if name.endswith(".md")] if listing.returncode == 0 else []
    return "\n".join(_git("show", f"{ref}:{name}").stdout for name in sorted(names))


def check_kept(base: str | None, tree: str | None = None) -> int:
    """AGENTS.md, in the working tree or in `tree`, has what the base has."""
    name = check_rows.DOCUMENT
    if base is None:
        return 0  # check_drift has said why nothing is compared
    against, which = base, base
    if tree is None:
        # A branch that is behind the base has not lost what the base got
        # since it left: the merge brings that. It is held to the base as it
        # left it. (In CI the working tree is the merge with the base, and in
        # a clone without the history `git merge-base` fails: the base itself.)
        fork = _git("merge-base", "HEAD", base).stdout.strip()
        tip = _git("rev-parse", "--verify", "--quiet", f"{base}^{{commit}}").stdout.strip()
        if fork and tip and fork != tip:
            against, which = fork, f"{base} as this branch left it ({fork[:7]})"
    old = _git("show", f"{against}:{name}")
    new = _git("show", f"{tree}:{name}") if tree else None
    if old.returncode != 0 or (new is not None and new.returncode != 0):
        print(f"  skip  {name}: it could not be read at {against if old.returncode != 0 else tree}")
        return 0
    here = new.stdout if new is not None else (ROOT / name).read_text(encoding="utf-8")
    if tree:
        moved = _git("show", f"{tree}:{check_rows.ARCHIVE}")
        done = moved.stdout if moved.returncode == 0 else ""
    else:
        done = (ROOT / check_rows.ARCHIVE).read_text(encoding="utf-8") if (ROOT / check_rows.ARCHIVE).exists() else ""
    base_rules, here_rules = rules_at(against), rules_at(tree)
    problems = lost(old.stdout, here, done, base_rules, here_rules)
    if not problems:
        print(f"  ok    {name}: it has the rows and the lines of {which}")
        gone = gone_lines(old.stdout, here, base_rules, here_rules)
        if gone:
            short = against if against == base else against[:7]
            print(f"  WARN  {name}: {len(gone)} line(s) of them are not here, inside the "
                  f"{MAY_LOSE_LINES} this file may lose — the first: \"{gone[0].strip()[:70]}\""
                  + (f", and {len(gone) - 1} more" if len(gone) > 1 else "") + f". "
                  f"`git diff {short} -- {name}` says whether this pull request took it; if it "
                  f"did, that is a line of the rules gone, whatever the tolerance allows.")
        return 0
    print(f"  FAIL  {name}: " + problems[0])
    for problem in problems[1:]:
        print(f"        {problem}")
    short = against if against == base else against[:7]
    print(f"        (the base is {which}.) A pull request changes its own row and takes nothing out. This is\n"
          f"        what a copy of the file from before those lines does, or one that a tool cut short, when it\n"
          f"        is written over the base's: `git checkout {short} -- {name}`, then make your own change\n"
          f"        again as one line (a patch or `sed`, not the whole file). `git diff {short} --stat -- {name}`\n"
          f"        then shows one or two lines. (A passage of the rules that stands in a file of {RULES}/\n"
          f"        has not been lost, and what the base has in {RULES}/ is counted with the rules.)")
    return 1


def own_cases() -> int:
    """`lost` on fixed texts: how many of its cases fail. Run with every call;
    it reads nothing but this file."""
    def document(rows: int, rules: int) -> str:
        table = "\n| | | | |\n".join(f"| **Task {n}** is open | `a.cpp` | | |" for n in range(rows))
        return ("# Rules\n\n" + "\n".join(f"A line of the rules, the {n}th." for n in range(rules))
                + "\n\n## Open tasks\n\n| Task | Files | Described in | Note |\n| --- | --- | --- | --- |\n" + table + "\n")
    whole = document(30, 100)
    struck = whole.replace("| **Task 7** is open", "| ~~**Task 7**~~ **Fixed in Phase 9**")
    filed = whole.replace("| **Task 7** is open | `a.cpp` | | |", "| **Task 7** ([task](docs/tasks/task-7.md)) | | | |")
    twice = filed.replace("| **Task 9** is open", "| **Task 7** is open")       # a second row of the title, with no file
    cases = [
        ("the same file", lost(whole, whole), []),
        ("a row rewritten, a row added, a paragraph added", lost(whole, document(31, 110).replace("**Task 7** is open", "**Task 7** is done")), []),
        ("a finished task's row is struck through and stays", lost(whole, struck), []),
        ("two rows gone: not asked about", len(lost(whole, document(28, 100))), 0),
        ("eighteen rows moved to the file of finished rows: nothing is lost",
         lost(whole, document(12, 100), "# Done\n\n" + "\n".join(f"| ~~**Task {n}**~~ is done | `a.cpp` | | |" for n in range(12, 30))), []),
        ("...fifteen of them moved and three gone: said, and which",
         lost(whole, document(12, 100), "\n".join(f"| ~~**Task {n}**~~ is done | `a.cpp` | | |" for n in range(15, 30))),
         ['"Open tasks" has 30 rows on the base and 12 here: "Task 12" and 2 more']),
        ("the table cut off: asked about, and the first row that is gone is named",
         lost(whole, document(12, 100)), ['"Open tasks" has 30 rows on the base and 12 here: "Task 12" and 17 more']),
        ("forty lines of the rules gone: not asked about", len(lost(whole, document(30, 60))), 0),
        ("a copy from before 45 lines of the rules: asked about",
         lost(whole, document(30, 55)),
         ['45 lines of the base outside the table are not here, nor in docs/rules/, the first: "A line of the rules, the 55th."']),
        ("both at once: two lines", len(lost(whole, document(12, 55))), 2),
        ("a passage that moved has lost nothing",
         lost(whole, whole.replace("A line of the rules, the 3th.\n", "") + "\nA line of the rules, the 3th.\n"), []),
        ("lines of the rules that went to docs/rules/ are not lost",
         lost(whole, document(30, 10), here_rules="# At length\n\n" + "\n".join(f"A line of the rules, the {n}th." for n in range(10, 100))), []),
        ("...and what docs/rules/ had on the base is held like the rules",
         [text[:66] for text in lost(document(30, 10), document(30, 10),
                                     base_rules="\n".join(f"A line of the rules, the {n}th." for n in range(10, 100)),
                                     here_rules="\n".join(f"A line of the rules, the {n}th." for n in range(10, 50)))],
         ["50 lines of the base outside the table are not here, nor in docs/r"]),
        ("one line of the rules gone: counted, and inside the tolerance it may lose",
         (lambda cut: (len(gone_lines(whole, cut)), lost(whole, cut)))(
             whole.replace("A line of the rules, the 7th.", "a rewrite of the passage")), (1, [])),
        ("forty-one gone: counted, and past the tolerance, so it fails",
         (lambda cut: (len(gone_lines(whole, cut)), len(lost(whole, cut)) > 0))(
             "\n".join(line for line in whole.split("\n")
                       if not re.fullmatch(r"A line of the rules, the (?:[0-9]|1[0-9]|2[0-9]|3[0-9]|40)th\.", line))),
         (41, True)),
        ("...and a line that stands in a file of docs/rules/ is not counted gone",
         len(gone_lines(whole, document(30, 99), "", "A line of the rules, the 99th.")), 0),
        ("the rules are what stands above the table", len(rules_of(whole.split("\n"))), 103),
        ("rules under their budget are in order", rules_weight(whole.split("\n"), None)[0], "ok"),
        ("rules over it, which this pull request made longer, fail",
         rules_weight(document(3, 1500).split("\n"), document(3, 1400).split("\n"))[0], "FAIL"),
        ("...and are told, when it did not", rules_weight(document(3, 1500).split("\n"), document(3, 1500).split("\n"))[0], "WARN"),
        ("...or when there is no base to say", rules_weight(document(3, 1500).split("\n"), None)[0], "WARN"),
        ("rows with their text in the table wait, and are weighed", task_rows(whole.split("\n"), None, lambda task: True)[1:], (30, 1130)),
        ("a row with its file is in order, and is not one that waits",
         task_rows(filed.split("\n"), whole.split("\n"), lambda task: True), ([], 29, 1093)),
        ("...a file that is not there is said", task_rows(filed.split("\n"), None, lambda task: False)[0],
         ['the row "Task 7" names docs/tasks/task-7.md, which is not there']),
        ("...and so is text put back into such a row",
         [problem[:60] for problem in task_rows(filed.replace("([task]", "x" * 700 + " ([task]").split("\n"), None, lambda task: True)[0]],
         ['the row "Task 7" is 752 bytes, and a row whose text is in a ']),
        ("a row that had its file on the base keeps the link",
         [problem[:44] for problem in task_rows(whole.split("\n"), filed.split("\n"), lambda task: True)[0]],
         ['the row "Task 7" has lost the link to its fi']),
        ("a finished row with its file gone short is not one that waits",
         task_rows(struck.replace("Task 7** is open", "Task 7**").split("\n"), None, lambda task: True)[1], 29),
        ("two rows of one title, one with its file and one that waits: no link is lost",
         task_rows(twice.split("\n"), twice.split("\n"), lambda task: True)[0], []),
        ("...and it is said once when the one that had a file has none",
         [problem[:44] for problem in task_rows(twice.replace(" ([task](docs/tasks/task-7.md))", " is open").split("\n"), twice.split("\n"),
                                                lambda task: True)[0]],
         ['the row "Task 7" has lost the link to its fi']),
        ("a file that says its task is done", says_done("# T\n\nThe task.\n\n**Done in Phase 9** ([phase](a.md)): it is.\n\n## Files\n"), True),
        ("...done under the heading of a part is not the task done",
         says_done("# T\n\nFour parts.\n\n## 1. One\n\n**Done in Phase 9**: the first.\n\n## 2. Two\n\nOpen.\n"), False),
        ("...nor is done with something left", says_done("# T\n\n**Done in Phase 9**: most.\n\n**Still open:** the rest.\n"), False),
        ("...and done with nothing left is done", says_done("# T\n\n**Done in Phase 9**: all.\n\n**Still open:** nothing from this row.\n"), True),
        ("...a file that says nothing of it is open", says_done("# T\n\nThe task, done in part since Phase 9.\n"), False),
        ("an open row whose file this pull request calls done: said",
         [problem[:75] for problem in task_rows(filed.split("\n"), filed.split("\n"), lambda task: True, lambda task: "here")[0]],
         ['the row "Task 7" is open and docs/tasks/task-7.md says its task is done ("*']),
        ("...one that was so on the base fails nobody, and is noted",
         (lambda notes: (task_rows(filed.split("\n"), filed.split("\n"), lambda task: True, lambda task: "base", notes)[0],
                         [note[:45] for note in notes]))([]),
         ([], ['the row "Task 7" is open and docs/tasks/task-'])),
        ("...and a struck row whose file says done is in order",
         task_rows(filed.replace("| **Task 7** (", "| ~~**Task 7**~~ **Done in Phase 9** (").split("\n"), filed.split("\n"),
                   lambda task: True, lambda task: "here")[0], []),
    ]
    failed = 0
    for name, got, wanted in cases:
        if got != wanted:
            failed += 1
            print(f"  FAIL  check_docs.py's own case \"{name}\": wanted {wanted!r}, got {got!r}")
    if not failed:
        print(f"  ok    check_docs.py's own cases ({len(cases)})")
    return failed


def _git(*args: str) -> subprocess.CompletedProcess[str]:
    return subprocess.run(
        ["git", *args], cwd=ROOT, capture_output=True, text=True
    )


def resolve_base(explicit: str | None) -> tuple[str | None, str | None]:
    """The ref to diff against, or (None, why not)."""
    candidates: list[str] = []
    if explicit:
        candidates.append(explicit)
    base_ref = os.environ.get("GITHUB_BASE_REF")
    if base_ref:
        candidates.append(f"origin/{base_ref}")
    candidates.append("origin/main")
    for ref in candidates:
        if _git("rev-parse", "--verify", "--quiet", ref).returncode == 0:
            return ref, None
    return None, f"no base ref resolvable (tried: {', '.join(candidates)})"


def added_lines(base: str, path: str) -> list[str] | None:
    """Lines the working tree adds to a file over the base, or None if the diff
    could not be run.

    The base is compared with the working tree and not with HEAD, because a
    diff against HEAD sees only what is committed and would call an uncommitted
    edit clean. On a pull request the working tree is the merge commit, so what
    this sees is what the pull request changes.
    """
    out = _git("diff", "--unified=0", base, "--", path)
    if out.returncode != 0:
        return None
    return [
        line[1:]
        for line in out.stdout.splitlines()
        if line.startswith("+") and not line.startswith("+++")
    ]


def bytes_added(base: str | None, path: str) -> int | None:
    """How many bytes the working tree adds to a file over the base.

    None when the base cannot be resolved, which is what makes the size check
    lenient below: without this the budget would fail a pull request that only
    happens to land after the file passed it.
    """
    if base is None:
        return None
    out = _git("diff", "--numstat", base, "--", path)
    if out.returncode != 0:
        return None
    fields = out.stdout.split()
    if not fields or fields[0] == "-":
        return 0
    try:
        return int(fields[0])
    except ValueError:
        return None


def check_size(base: str | None) -> int:
    """The budget fails a pull request that grows the file past it, and only
    that pull request.

    An absolute size check would fail every later pull request once the file
    reached its budget, including ones that never touched it — which in a
    repository where several agents work at once means failing work that did
    nothing wrong. So: over budget and growing is a failure; over budget and
    not growing is reported, and left to whoever is moving sections out.
    """
    failures = 0
    for name, budget in BUDGETS.items():
        path = ROOT / name
        if not path.is_file():
            print(f"  ok    {name}: absent")
            continue
        size = path.stat().st_size
        if size <= budget:
            print(f"  ok    {name}: {size:,} / {budget:,} bytes "
                  f"({budget - size:,} left)")
            continue

        grew = bytes_added(base, name)
        over = size - budget
        if grew is None:
            print(f"  WARN  {name}: {size:,} bytes is over the "
                  f"{budget:,}-byte budget by {over:,}, and no base ref could "
                  f"be resolved to say whether this pull request grew it")
            continue
        if grew > 0:
            failures += 1
            print(f"  FAIL  {name}: {size:,} bytes is over the "
                  f"{budget:,}-byte budget by {over:,}, and this pull request "
                  f"adds {grew:,} lines to it")
            print(f"        new write-ups go in docs/ (docs/README.md)")
        else:
            print(f"  WARN  {name}: {size:,} bytes is over the "
                  f"{budget:,}-byte budget by {over:,}, but this pull request "
                  f"does not grow it — left for the migration")
    return failures


def says_done(text: str) -> bool:
    """Whether a task's file says its task is finished: a line that begins
    `**Done in` above the first `## ` heading, and no `**Still open:**` that
    names something.

    Until 7 December 2026 nothing held a row against its file. #774, #789
    and #857 each wrote "**Done in Phase N**" at the top of its task's file
    and left the row of the table as it was, open, where the rule is to
    strike it through; the landing session landed the third itself and saw
    it no more than their agents did. The three rows stood open for three
    days, two days and ten hours, and an agent looking for work was offered
    three tasks that were done.

    A file whose parts are numbered says "Done in" under the heading of a
    part (`## 1. ...`), and its task is open while a part is: that is not
    this.
    """
    lines = text.split("\n")
    if any(line.startswith("**Still open:**") and not re.match(r"\*\*Still open:\*\*\s*nothing\b", line, re.I)
           for line in lines):
        return False
    for line in lines:
        if line.startswith("## "):
            return False
        if line.startswith("**Done in"):
            return True
    return False


def task_rows(here: list[str], base: list[str] | None, there, done=None,
              notes: list[str] | None = None) -> tuple[list[str], int, int]:
    """What is wrong with the rows of "Open tasks" whose text is in a file,
    how many rows still have their text in the table, and how many bytes
    those rows are. `there(path)` says whether a file is in the tree.

    A row that has its file is its title and the link, and stays that: the
    text is the file's. A row that has none yet is nobody's failure: the
    landing session moves it at the end of a watch.

    `done(path)` says whether the file of an open row calls its task
    finished (says_done): "here" when this pull request wrote that, which is
    wrong with it; "base" when the base says it already, which goes to
    `notes` for the landing session and fails nobody.
    """
    problems: list[str] = []
    span = check_rows.table_span(check_rows.mended(here)[0])
    if span is None:
        return problems, 0, 0
    lines = check_rows.mended(here)[0]

    def with_file(rows: list[str]) -> dict[str, int]:
        """How many rows of each title have a file. Two rows can have one
        title (two did on 30 November 2026, when one of them was moved to
        its file and the other was held by a pull request), so a title that
        has a file says nothing of a row: the count does."""
        count: dict[str, int] = {}
        for row in rows:
            if check_rows.task_file(row) and check_rows.title_of(row):
                count[check_rows.title_of(row)] = count.get(check_rows.title_of(row), 0) + 1
        return count

    had_file: dict[str, int] = {}
    if base is not None:
        base_lines = check_rows.mended(base)[0]
        base_span = check_rows.table_span(base_lines)
        had_file = with_file(base_lines[base_span[0]:base_span[1]] if base_span else [])
    has_file = with_file(lines[span[0]:span[1]])
    told = set()
    waiting = weight = 0
    for line in lines[span[0]:span[1]]:
        if check_rows.is_empty_row(line):
            continue
        title = (check_rows.title_of(line) or line[2:60])[:60]
        path = check_rows.task_file(line)
        if path is None:
            whole = check_rows.title_of(line)
            if had_file.get(whole, 0) > has_file.get(whole, 0):
                if whole not in told:
                    told.add(whole)
                    problems.append(f"the row \"{title}\" has lost the link to its file: a row is its title and "
                                    f"`([task](docs/tasks/NAME.md))`, and the task's text is that file")
            elif not check_rows.is_done_row(line) or len(line.encode()) > check_rows.ROW_LIMIT:
                waiting += 1
                weight += len(line.encode()) + 1
        elif not there(path):
            problems.append(f"the row \"{title}\" names {path}, which is not there")
        elif len(line.encode()) > check_rows.ROW_LIMIT:
            problems.append(f"the row \"{title}\" is {len(line.encode()):,} bytes, and a row whose text is in a file is "
                            f"its title and the link, {check_rows.ROW_LIMIT} at most: what the task did and what is "
                            f"open is written in {path}")
        elif done is not None and not check_rows.is_done_row(line):
            whose = done(path)
            if whose == "here":
                problems.append(f"the row \"{title}\" is open and {path} says its task is done (\"**Done in ...\"): "
                                f"strike the row's title through (AGENTS.md, \"The files every pull request changes\", "
                                f"point 5), or say in the file what is left (`**Still open:** ...`)")
            elif whose == "base" and notes is not None:
                notes.append(f"the row \"{title}\" is open and {path} says its task is done: it was so on the base, and "
                             f"the landing session strikes it")
    return problems, waiting, weight


def check_tasks(base: str | None) -> int:
    """The rows of "Open tasks" and their files, and what AGENTS.md weighs."""
    name = check_rows.DOCUMENT
    path = ROOT / name
    here = path.read_text(encoding="utf-8").split("\n")
    old = _git("show", f"{base}:{name}") if base else None
    base_lines = old.stdout.split("\n") if old is not None and old.returncode == 0 else None
    def done(task: str) -> str | None:
        """Whether the file of an open row says its task is done, and since when."""
        try:
            text = (ROOT / task).read_text(encoding="utf-8")
        except OSError:
            return None
        if not says_done(text):
            return None
        before = _git("show", f"{base}:{task}") if base else None
        return "base" if before is None or (before.returncode == 0 and says_done(before.stdout)) else "here"

    notes: list[str] = []
    problems, waiting, weight = task_rows(here, base_lines, lambda task: (ROOT / task).is_file(), done, notes)
    for problem in problems:
        print(f"  FAIL  {name}: {problem}")
    for note in notes:
        print(f"  WARN  {name}: {note}")
    verdict, words = rules_weight(here, base_lines)
    print(f"  {verdict:<4}  {name}: {words}")
    if verdict == "FAIL":
        problems.append(words)
    size = path.stat().st_size
    rest = size - weight
    wait = (f"; {waiting} row(s) of \"Open tasks\", {weight:,} bytes, have their text in the table still, and the "
            f"landing session moves it to docs/tasks/ at the end of a watch") if waiting else ""
    if rest <= AGENTS_BUDGET:
        print(f"  ok    {name}: {rest:,} / {AGENTS_BUDGET:,} bytes without them ({size:,} in all){wait}" if waiting
              else f"  ok    {name}: {size:,} / {AGENTS_BUDGET:,} bytes ({AGENTS_BUDGET - size:,} left)")
        return len(problems)
    grew = None
    if base_lines is not None:
        _p, _w, base_weight = task_rows(base_lines, None, lambda task: True)
        grew = rest - (len("\n".join(base_lines).encode()) - base_weight)
    if grew is not None and grew > 0:
        print(f"  FAIL  {name}: {rest:,} bytes without the rows that wait for their files, over the {AGENTS_BUDGET:,} "
              f"it may weigh by {rest - AGENTS_BUDGET:,}, and this pull request adds {grew:,}. Every agent reads this "
              f"file before every task: what happened and why goes in the write-up, and a rule is a sentence{wait}")
        return len(problems) + 1
    print(f"  WARN  {name}: {rest:,} bytes without the rows that wait for their files, over the {AGENTS_BUDGET:,} it may "
          f"weigh by {rest - AGENTS_BUDGET:,}" + (", but this pull request does not grow it" if grew is not None else "") + wait)
    return len(problems)


def check_drift(base: str | None, why_not: str | None) -> int:
    if base is None:
        print(f"  skip  new write-ups in the wrong place: {why_not}")
        return 0
    print(f"  diff  against {base}")
    failures = 0
    for name, pattern in DRIFT.items():
        lines = added_lines(base, name)
        if lines is None:
            print(f"  skip  {name}: the diff against {base} could not be run")
            continue
        bad = [line for line in lines if pattern.match(line)]
        if bad:
            failures += 1
            print(f"  FAIL  {name}: {len(bad)} new write-up heading(s) added")
            for line in bad[:5]:
                print(f"        + {line[:100]}")
            print(f"        a new write-up goes in "
                  f"{'docs/phases/' if name == 'ARCHITECTURE.md' else 'docs/findings/'}"
                  f" (docs/README.md)")
        else:
            print(f"  ok    {name}: no new write-up headings")
    # Two notes, and neither a failure: a pull request that is finished
    # would have to go round CI again for a line of an index or of a table.
    listed = [line for line in added_lines(base, "AUDIT.md") or [] if LISTED_FINDING.match(line)]
    if listed:
        print(f"  note  AUDIT.md: {len(listed)} new line(s) in the list \"Resolved findings\". "
              f"Add none: the file in docs/findings/ is the entry, and a line at the end of "
              f"that list is in conflict with every other pull request's "
              f"(AGENTS.md, \"The files every pull request changes\", point 3)")
    rows = check_rows.report((ROOT / "AGENTS.md").read_text(encoding="utf-8").split("\n"))
    if rows:
        print(rows)
    return failures


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--base", help="the ref to diff against "
                                   "(default: $GITHUB_BASE_REF, else origin/main)")
    ap.add_argument("--kept", metavar="TREE", help="only whether the AGENTS.md of this tree or commit "
                                                   "has what the base has")
    args = ap.parse_args()

    base, why_not = resolve_base(args.base)
    if args.kept:
        if base is None:
            print(f"  skip  {why_not}")
            return 0
        return 1 if check_kept(base, args.kept) else 0

    print("check_docs: the shape of the documents")
    own_failures = own_cases()
    size_failures = check_size(base)
    drift_failures = check_drift(base, why_not)
    kept_failures = check_kept(base)
    task_failures = check_tasks(base)

    total = own_failures + size_failures + drift_failures + kept_failures + task_failures
    print(f"\ncheck_docs: {total} failure(s)")
    return 1 if total else 0


if __name__ == "__main__":
    sys.exit(main())
