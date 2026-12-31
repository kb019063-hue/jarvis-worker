#!/usr/bin/env python3
"""What the open pull requests claim, and whether one is ready to be merged.

    python3 tools/ci/check_pr.py             # the claims, the numbers taken, the next free pair
    python3 tools/ci/check_pr.py claim N     # after opening #N: are its numbers and its files free
    python3 tools/ci/check_pr.py merge N     # when #N is finished: merge it, or leave it to the watch
    python3 tools/ci/check_pr.py landed N    # during a watch: wait for the landing session's answer
    python3 tools/ci/check_pr.py watch       # is a watch on, and what would it take now
    python3 tools/ci/check_pr.py numbers     # the open pull requests that must change a number first
    python3 tools/ci/check_pr.py --self-test # how a claim and the board are read, on fixed texts; no network

With no argument, with `claim N`, `merge N` and `watch` a line begins `!!`
when a job of `main`'s own newest CI run has failed: the tree your branch was
made from may be broken, and by whom is in that run (`run_report.py --run`).

AGENTS.md says what a claim is and what has to be true before a merge. Each
of those was missed at least once by an agent that had read it, because each
is a thing to look up at a moment when the work feels finished. This looks
them up. It reads; it changes nothing on GitHub (but for the two commands of
the landing session, below). In the clone it fetches `main` and the pull
request it is asked about, and `merge N` may check a tree out into a scratch
directory and remove it again; no branch moves.

The watch
---------
Only a landing session merges (AGENTS.md, "Working together"): in its watch
it tests what is finished together, in one CI run, and merges each pull
request as it is. Whether a watch is on is said by one comment on the board
(the open pull request whose title begins with `BOARD:`), which the landing
session rewrites at every look:

    Lander: WATCH ON until 2026-11-23 12:00 UTC. Last look 2026-11-23 05:00 UTC.
    Lander: WATCH OFF since 2026-11-23 12:01 UTC. ...

A watch is on when the last such comment says ON, its end has not come, and
its last look is at most 30 minutes old. A landing session that has died
(its login ended, its turn was cut) stops looking, and half an hour later
every agent is told "no watch is on" without anybody having to say so.

Since 10 December 2026 nobody merges their own pull request: everything
lands through a watch (NOBODY_MERGES below says why). `merge N` therefore
ends with "do not merge" (exit 3) where it once said "ready", watch or no
watch, and does not ask for `main` to be merged in: a `main` that has moved
is the landing session's to deal with. While a watch is on, the last lines
say to wait with `landed N`; with none on, that #N waits as it is for the
next one. `--landing` after it is a landing session asking about a pull
request it is about to merge, and only that gets "ready".

`landed N` waits, up to four minutes a call (`--wait SECONDS` for another
time), and says which of five things is true: #N has landed (exit 0); it is
yours again, with what the landing session wrote on the board, or with the
reason it is not something a watch takes (exit 1); no watch is on any more,
and #N waits for the next one (exit 2); nothing yet, run it again (exit 3);
something was written about it that is no return and that its agent has
not answered, in #N or on the board (exit 4). It is run again for as long
as the watch is on (the person, 11 December 2026: an agent that reports
and ends its turn the moment its pull request is finished is not there
when the trial's note comes, and nothing wakes it).

`watch` lists the open pull requests in two groups: finished, green on the
head and mergeable, which is what the landing session takes, with whether
each can be merged at once (`main` is in its head) or goes into a lot; and
the rest, each with its reason. A pull request the landing session sent back
(`Lander: #N is yours again (head abc1234): why`, on the board) is left
alone until its head is another commit.

`watch --beat "YYYY-MM-DD HH:MM"` and `watch --off "what it did"` are the
landing session's: they write the status comment (`--name NAME` when the
landing session is not called Lander). They are the only two commands here
that write anything on GitHub.

`claim N` fails (exit 1) when
  - #N does not begin with the `Task:`, `Files:` and `Phase P, finding F`
    lines;
  - its phase or its finding is on `main` already, or an open pull request
    with a lower number has it (of two that took a number at the same
    moment, the later one moves);
  - a file it names or has changed, and that `main` does not have, belongs
    to an open pull request with a lower number (a file `main` has can be
    changed by both: the one that lands second merges `main`, and `claim N`
    says so without refusing). The files every pull request changes (AGENTS.md lists
    them) do not count;
  - (a note, not a failure) it has no `Agent:` line: AGENTS.md, "Working
    together", asks each agent for a name of its own since 22 November;
  - it is behind `main` and no longer merges into it. This was not asked
    until a "Land #N" was opened from a base 39 commits old: every question
    above answered "correct claim", and GitHub was the first thing to say
    CONFLICTING. A branch that is behind but still merges is a note, not a
    refusal, because most pull requests are behind by the time they land.

`merge N` fails when
  - the title still begins with `WIP:`;
  - GitHub does not report the pull request as mergeable;
  - `main` has moved since it was merged in, by more than documents and the
    checks that read them: whatever CI said, it said about another tree;
  - CI has not passed on the head commit. A head commit that was pushed with
    `[skip ci]` is accepted when CI passed on a commit before it and nothing
    but documents changed since, and a pull request that changes documents
    only needs no CI run of its own;
    (neither of the two is asked when the merge would put on `main`, file
    for file, the tree of a commit CI passed on: see "The same tree" below)
  - the checks that read documents fail on what would be merged (see below);
  - its phase or finding is on `main` already.
It no longer fails when README.md states another number of unit suites than
tests/test_suite.cpp and tests/suites/ hold: that count is the landing session's to
refresh (AGENTS.md, "Working together"; tools/ci/check_numbers.py says what
it cost while every pull request edited it), and `merge N` only notes it.

A pull request whose title begins with `BOARD:` or `WATCH:` claims nothing
and is left out of the claims: the first is where the landing session says
whether a watch is on and what it sent back, the second is the landing
session's own, which holds the heads of the pull requests it is testing
together and none of their files.
`merge N` says "not ready" for the board whatever else is true of it: it is
never merged.

Documents, and the 28 minutes they used to cost
------------------------------------------------
Until 18 November every commit on `main` sent every finished pull request
back for a whole CI run, a line of README.md like any other. On that morning
`main` moved eight times in three hours and twenty minutes; #86 merged
`main` six times after its work was done and #73 thirteen times in all, each
time for 28 minutes of CI, and the agents that did not wait merged behind
`main` instead (#76, #77, #84, #91; the last left `main` failing for 25
minutes).

Nothing in CI reads a document but four quick steps: `make check-numbers`,
and the three of the job "Documentation shape" (`tools/ci/check_docs.py` and
the self-tests of `tools/next_ids.py` and of this file). So when the only
difference between the tree CI passed on and the tree that would be merged
is in documents (`*.md` at the top of the tree, `docs/`, the `README.md` of
a test directory) or, on the side of `main`, in those checks themselves
(`tools/ci/`, `tools/next_ids.py`), every other step of CI would say again
what it said, and those four are run here instead: on the head commit, or
on the commit GitHub would make by merging, in a scratch worktree that is
removed afterwards. They take seconds.

The same tree
-------------
The plainest case of that rule: merging would put on `main` the very tree a
run passed on, file for file. It was met on 19 November by #118, which
carried the head commits of four finished pull requests while the agent of
one of them came back and was about to merge its own. Whichever of the two
is merged first, `main` moves, by commits the other has in it already, and
the tree of the other, merged, is what it was. Asking it for a second run
would be asking CI to read the same files again. So when `git merge-tree`
of `main` and the head gives the tree of a commit CI passed on (the head, or
one before it along the branch), that is said, and the four quick checks
are run against the new `main` as above. Two trees are the same when git
gives them the same name; nothing is compared by eye.

Everything else is asked of GitHub through `gh` (which has to be logged in),
and nothing of the local clone: a sandbox's clone is shallow, and a shallow
clone answers "is `main` in this commit" wrongly. The other exception is
the numbers `main` has: `tools/next_ids.py` reads them out of git, from the
commit that GitHub says `main` is at. Run it inside the repository, so that
`gh` knows which one is meant.

The one exception is the set of numbers taken, which comes from
`tools/next_ids.py --taken --ref main` — that tool reads `main` out of git
rather than off the disk, and it is the allocator the rest of the repository
uses, so the two cannot drift apart.
"""

from __future__ import annotations

import inspect
import json
import os
import re
import subprocess
import sys
import tempfile
import time
from datetime import datetime, timedelta, timezone
from pathlib import Path
from typing import NamedTuple

ROOT = Path(__file__).resolve().parent.parent.parent
sys.path.insert(0, str(Path(__file__).resolve().parent))
import ghjson   # the one GitHub JSON reader; see its docstring for why
NEXT_IDS = ROOT / "tools" / "next_ids.py"      # the one allocator

# AGENTS.md, "The files every pull request changes", and the two it leaves out.
SHARED = {
    "README.md", "ARCHITECTURE.md", "AUDIT.md", "AGENTS.md", "ROADMAP.md",
    "tests/test_suite.cpp", "Makefile", ".github/workflows/ci.yml",
    "tools/ci/retired.txt",     # a successor adds the name of the chat the person retired (RETIRED, below)
}
# The directories every pull request adds a file of its own to, named by its
# own number. A `Files:` line that names one of them bare ("`docs/phases/`")
# would claim every other pull request's file there, since a name that ends
# in `/` is every file under it: at 02:53 UTC on 25 November #390 and #395
# said so of all three, and `claim N` told each of the six pull requests
# opened after #390 that #390 "had" its phase, its finding and its suite
# first. Named bare they claim nothing; a file in them is claimed by name.
SHARED_DIRECTORIES = ("docs/phases", "docs/findings", "tests/suites")
# What a tool installed is not the repository's. #621 said it was finished on
# 30 November 2026 with 1,480 files of `node_modules/` in its head, 358,000
# lines: jsdom and the 29 packages it needs, installed at the root for a
# comparison. `git add -A` takes whatever .gitignore does not name, and it
# did not name that directory (the oracles install theirs under `build/`).
# Its own run passed, as it would: nothing compiles those files.
INSTALLED_RE = re.compile(r"(?:^|.*/)(node_modules|\.venv|venv|__pycache__|\.pytest_cache)/")
# A file there that is named before its number is known: `docs/phases/N-*.md`.
# The `Files:` line is written when the pull request is opened, and the number
# is what opening it gives. At 06:09 UTC on 25 November #415 and #421 had both
# written `tests/suites/N-*.cpp, docs/phases/N-*.md, docs/findings/N-*.md`,
# the words of this file's own advice ("name your own files"), and `claim 421`
# said that #415 "had" the three first and that two pull requests cannot both
# make them; #421's agent wrote that it would add no phase, finding or suite
# while they were held. They are no file's name. A name there that begins
# with a number is a file's (`419-*.md` too: only #419 may make it).
NOT_YET_NUMBERED = re.compile(
    r"^(?:docs/phases|docs/findings|tests/suites)/"
    r"(?:(?:N+|n+|X+|x+|#+|PR)[-_.…*]|[<{\[]|\*|…|\.\.\.)")
# What no step of CI reads but the four checks named below: the documents at
# the top of the tree, everything under docs/, and the README.md of a test
# directory. Not every `.md`: tools/conformance/run_wpt.py fails for any file
# under tests/wpt/ that its manifest does not list, whatever it is called.
DOCUMENT = re.compile(r"^(?:[^/]+\.md|docs/.+|tests/[^/]+/README\.md)$")
# The documents, and the checks that read them.
QUICK = re.compile(r"^(?:[^/]+\.md|docs/.+|tests/[^/]+/README\.md|tools/ci/.+|tools/next_ids\.py)$")
# Those checks: the first step of CI's "Build & unit tests" and the three of
# "Documentation shape". `{main}` is the commit of `main` to compare with.
QUICK_CHECKS = (
    ("check_numbers.py", ("tools/ci/check_numbers.py",)),
    ("check_docs.py", ("tools/ci/check_docs.py", "--base", "{main}")),
    ("next_ids.py --self-test", ("tools/next_ids.py", "--self-test")),
    ("check_pr.py --self-test", ("tools/ci/check_pr.py", "--self-test")),
    ("check_suites.py", ("tools/ci/check_suites.py",)),
)
# "No phase, no finding:", "takes no phase or finding number", "is not a phase".
# A pull request that claims no numbers has to say that it claims none, rather
# than merely omit the line: silence is how a number gets forgotten, not how a
# numberless change announces itself.
NO_NUMBERS_RE = re.compile(
    r"no phase,? (?:no|or) finding|takes no phase|is not a phase|not a phase and takes no",
    re.IGNORECASE,
)
# What a file name in a `Files:` line can be followed by: the closing backtick,
# and the full stop, semicolon or colon of the sentence around it.
FILE_NAME_END_RE = re.compile(r"[`.;:\s]+$")
REPO = "repos/{owner}/{repo}"      # `gh api` fills the two in from the clone
# The board and a watch (AGENTS.md, "Working together") are pull requests and
# claim nothing: no task, no numbers, no files.
NOT_A_CLAIM_RE = re.compile(r"^(?:BOARD|WATCH):")
# The board is never merged: it would be closed by it, and it is where the
# agents find each other.
NEVER_MERGED_RE = re.compile(r"^BOARD:")
# `Agent: Heron`: the name an agent gave itself, the same in all its pull requests.
# Not `Agent: <the name you gave yourself>`, which is what `next_ids.py --pr-body`
# prints for it to be written over.
AGENT_RE = re.compile(r"^Agent:\s*([^\s,;.<>]+)")

# The watch (AGENTS.md, "Working together"). One comment on the board says
# whether a watch is on: the landing session writes it when the watch begins
# and rewrites its "Last look" at every look. A watch whose last look is older
# than this many minutes is taken to have died. On 23 November the login to
# GitHub ended for every session in the middle of a watch, and the board went
# on saying "a watch is on until 06:30" for an hour after nobody was looking.
QUIET_AFTER_MINUTES = 30
STAMP = "%Y-%m-%d %H:%M"
WATCH_ON_RE = re.compile(r"^(\w+): WATCH ON until (\d{4}-\d\d-\d\d \d\d:\d\d) UTC\. "
                         r"Last look (\d{4}-\d\d-\d\d \d\d:\d\d) UTC\b")
WATCH_OFF_RE = re.compile(r"^(\w+): WATCH OFF\b")
# What the landing session writes on the board about a pull request it cannot
# land. The head commit is part of it: the pull request is left alone until
# its head is another one, and nothing is compared by its time.
YOURS_AGAIN_RE = re.compile(r"^\w+: #(\d+) is yours again \(head ([0-9a-f]{7,40})\)")
# The line that says which pull requests a lot holds, each with its head:
# "Lander: lot of 03:01 UTC: #305 (`52fe97d`), #310 (`0a0ffab`) with `main` …".
LOT_RE = re.compile(r"^\w+: (?:\*\*)?(?:the last )?lot of ")
# The third line of a claim since 24 November 2026: the pull request's own
# number is its phase and its finding (AGENTS.md, "Before starting", point
# 2). GitHub gives every pull request another number, so two agents who
# start in the same minute cannot take the same one, which the next free
# pair of `tools/next_ids.py` let them do: in one hour of that morning four
# pull requests of twelve had to be renumbered after they were finished.
# "Phase and finding: this pull request", in #517, is the same claim with one
# word less. On 2 December 2026 it was called no claim: the text "does not
# begin with the Task: and Files: lines and the line of its numbers", of a
# text that had all three, and nothing said which line was meant.
OWN_NUMBER_RE = re.compile(r"^Phase and finding:\s*(?:this|the) pull request(?:'?s?(?: own)? number\b|[\s.]*$)", re.IGNORECASE)
OWN_NUMBER_WRITTEN_RE = re.compile(r"^Phase and finding:\s*#?(\d+)\b", re.IGNORECASE)
# The line by its first words, whatever comes after them. Three times a third
# line that said the right thing in other words was called no claim: #633 on
# 30 November 2026 ("Phase and finding: 633 (this pull request's number)"),
# #517 on 2 December ("Phase and finding: this pull request"), and #686 on 3
# December ("Phase and finding: Phase 686, finding 686"). #633 and #686 were
# finished when they were told so, and each time one more way of writing it
# was let in. What the rule asks is that the number is the pull request's
# own: a line that begins with these words and names no other number says
# that.
PHASE_AND_FINDING_RE = re.compile(r"^Phase and finding:", re.IGNORECASE)
# A line end written out as the two characters backslash and n, before what
# should begin a line of the claim. `gh pr create --body "Task: a\nFiles: b"`
# makes such a text: the shell leaves the two characters as they are.
WRITTEN_END_RE = re.compile(r"\\n\s*(?:Task:|Files:|Phase |No phase|Agent:)")
# The label that starts every job of CI on a pull request when it is taken
# off (.github/workflows/ci.yml). Until 25 November 2026 it was also what
# made a pull request's runs short while it was on; every run a push starts
# is short now, with or without it.
LOT_LABEL = "lot"
WATCH_ON_TEXT = (
    "Only a landing session merges, watch or no watch (since 10 December 2026). While this line says ON and "
    "its last look is less than {quiet} minutes old, a pull request that is finished (no `WIP:` in its title), "
    "green on its head commit and mergeable is taken as it is: push nothing more to it, do not merge `main` "
    "into it, and wait with `python3 tools/ci/check_pr.py landed N`. What cannot be landed is said here, as "
    "`{name}: #N is yours again (head abc1234): why`. (AGENTS.md, \"Working together\".)"
)
# Since 10 December 2026, on the person's word of the 9th: nobody merges their
# own pull request, and everything lands through a watch. From 8 to 9 December
# five pull requests that their agents merged with no watch on (#940, #944,
# #949, #952, #983) each lost cases that `main` had as the browser has them:
# `merge N` asked for main in the head and every job of CI, and neither is the
# trial in the reference browser that a watch runs (docs/rules/landing.md).
# With a second landing session whose watches run long, nothing has to wait
# long for one.
NOBODY_MERGES = "nobody merges their own pull request since 10 December 2026: everything lands through a watch"
WATCH_OFF_TEXT = (
    "No watch is on, and nobody merges their own pull request (since 10 December 2026): everything lands "
    "through a watch. A pull request that is finished (no `WIP:` in its title, no draft), green on its head "
    "commit and mergeable waits as it is for the next watch: push nothing more to it, do not merge `main` "
    "into it, and go on waiting with `python3 tools/ci/check_pr.py landed N`, which says when to end the turn "
    "(an hour after this watch ended, if no other has begun). (AGENTS.md, \"Working together\".)"
)


def gh(*arguments: str, check: bool = True) -> str:
    """`gh`, run through tools/ci/ghjson.exec_gh — the fleet's one transport.

    The contract is unchanged, because callers depend on it: a failure still ends this script with
    the command and gh's stderr. What changed is that there is now a timeout (600 s): without one,
    a `gh` that hung inside `landed N` left an agent waiting forever with neither an answer nor an
    error."""
    result = ghjson.exec_gh(*arguments)
    if check and result.returncode != 0:
        sys.exit(f"gh {' '.join(arguments)}\n{result.stderr.strip()}")
    return result.stdout


def gh_api(path: str, timeout: int = 30) -> subprocess.CompletedProcess:
    """One `gh api PATH` with the short timeout these lookups deserve.

    Through the shared transport, so the timeout and the repair are the fleet's and not this
    function's: every one of these callers treats a failed lookup as "no answer" rather than an
    error, and a hung `gh` would have meant waiting forever for an answer that never comes."""
    return ghjson.exec_gh("api", f"{REPO}/{path}", timeout=timeout)


def gh_json(*arguments: str):
    text = gh(*arguments)
    # The repair lives in tools/ci/ghjson.py now, so every reader in the fleet's
    # tools gets it and not only the ones that came to this function. A comment or
    # a commit message carrying a raw backslash before a letter u makes the JSON
    # GitHub returns invalid: on 29 December 2026 that blinded the board for every
    # agent for 38 minutes (#1601's head commit, then #1378's comment 8176557480).
    return ghjson.loads(text)


def file_at(path: str, ref: str) -> str:
    """A file of the repository as it is at a commit or on a branch."""
    return gh("api", f"{REPO}/contents/{path}?ref={ref}", "-H", "Accept: application/vnd.github.raw")


def own_file_suites(ref: str) -> int:
    """The suites that are files of their own at a commit or on a branch.

    The `.cpp` files of tests/suites/, one suite each: tools/ci/check_suites.py
    holds a file to that, so the names are enough and no file is read. A commit
    from before 23 November 2026 has no such directory, and the answer is 0.
    """
    listed = gh("api", f"{REPO}/contents/tests/suites?ref={ref}", "--jq",
                '[.[] | select(.type == "file" and (.name | endswith(".cpp")))] | length', check=False)
    return int(listed) if listed.strip().isdigit() else 0


def without_remarks(line: str) -> str:
    """A line of a `Files:` list without what is said in brackets.

    Brackets inside the brackets are part of the remark. They used not to be:
    of "`src/a.cpp` (the `f()` helper)" the first closing bracket ended the
    remark, "` helper)" stayed, and the name that was read was no file's. On
    20 November that hid a clash: #163 named `src/js/BuiltinsArray.cpp` that
    way thirty-one seconds after #161 had claimed it, and was told nothing.
    """
    kept, depth = [], 0
    for character in line:
        if character == "(":
            depth += 1
        elif character == ")":
            if depth == 0:
                break               # a bracket that closes nothing: read the line the old way
            depth -= 1
        elif depth == 0:
            kept.append(character)
    else:
        if depth == 0:
            return "".join(kept)
    return re.sub(r"\([^)]*\)", "", line)   # brackets that do not pair up


def claim_of(pr: dict) -> dict:
    """The claim a pull request makes: the three lines AGENTS.md asks for."""
    body = (pr.get("body") or "").replace("\r\n", "\n")
    head = body.split("\n")[:16]
    task = next((line for line in head if line.startswith("Task:")), None)
    agent = next((m.group(1) for m in (AGENT_RE.match(line) for line in head) if m), None)
    # A change that takes no numbers says so, in place of the `Phase P, finding F`
    # line. AGENTS.md: "A change like this one -- documents, tooling, CI, nothing
    # that moves a scoreboard -- is not a phase and takes no phase or finding
    # number." #76 was merged saying "No phase, no finding:", and this used to
    # call it a missing claim, which is a wrong answer rather than an error: it
    # blocks work that announced itself correctly.
    no_numbers = NO_NUMBERS_RE.search(body) is not None
    numbers = next((m for m in (re.match(r"Phase (\d+), finding (\d+)\s*$", line) for line in head) if m), None)
    phase = int(numbers.group(1)) if numbers else None
    finding = int(numbers.group(2)) if numbers else None
    own_number = numbers is None and any(OWN_NUMBER_RE.match(line) for line in head)
    if numbers is None and not own_number:
        # "Phase and finding: 633 (this pull request's number)", in #633: the
        # line with the number written out. It is the same claim when the
        # number is the pull request's own, and on 30 November 2026 it was
        # called no claim at all: #633 was finished, and was told that its
        # text does not begin with the three lines. Another number there is
        # still no claim line: the rule is the pull request's own number.
        written = next((line for line in head if PHASE_AND_FINDING_RE.match(line)), None)
        its = [int(n) for n in re.findall(r"\d+", written.split(":", 1)[1])] if written else []
        own_number = bool(its) and all(n == pr.get("number") for n in its)
    if own_number:
        phase = finding = pr["number"]
    elif numbers is None:
        # No claim line: what the title says is still a number somebody is using.
        in_title = re.search(r"\bPhase (\d+)\b", pr["title"])
        phase = int(in_title.group(1)) if in_title else None
        in_title = re.search(r"\b[Ff]inding (\d+)\b", pr["title"])
        finding = int(in_title.group(1)) if in_title else None

    # `Files:` and the lines that continue it, up to an empty line or the next of the three.
    named: set[str] = set()
    has_files_line = False
    collecting = False
    for line in head:
        if line.startswith("Files:"):
            has_files_line = collecting = True
            line = line[len("Files:"):]
        elif collecting and (not line.strip() or line.startswith("Task:") or re.match(r"Phase \d+", line)
                             or PHASE_AND_FINDING_RE.match(line) or NO_NUMBERS_RE.search(line)):
            # The third line of a claim ends the list whichever of its two forms
            # it has. `No phase, no finding: ...` used to be read on as more
            # files, so two pull requests without numbers shared one called
            # "No phase", and the later was told to stay out of it.
            collecting = False
        if collecting:
            for part in re.split(r"[,;]", without_remarks(line)):
                # A name in backticks is the name, whatever is said around it
                # ("new `src/a.cpp`", "`src/a.cpp` -- the helper").
                quoted = re.search(r"`([^`]+)`", part)
                if quoted:
                    part = quoted.group(1)
                # "`docs/x.md`." at the end of a sentence is docs/x.md; a name
                # may begin with a full stop (.github/...), so only the end.
                part = FILE_NAME_END_RE.sub("", part.strip().lstrip("`").strip())
                if part:
                    named.add(part)
    changed = {entry["path"] for entry in pr.get("files") or []}
    return {
        "number": pr["number"],
        "title": pr["title"],
        "task": task[len("Task:"):].strip() if task else None,
        "agent": agent,
        "files": named | changed,       # what it says it will change, and what it has changed
        "has_claim_lines": task is not None and has_files_line and (numbers is not None or own_number or no_numbers),
        # Which of the three its first lines have not, by name: "no claim" told
        # #517 nothing, whose third line alone was not read.
        "lacks": [name for name, there in (("`Task:`", task is not None), ("`Files:`", has_files_line),
                                           (f"`Phase and finding: {pr['number']}`", numbers is not None or own_number or no_numbers))
                  if not there],
        # Its line ends are written out as two characters, so that the claim
        # is one line (#673, below).
        "written_ends": any(WRITTEN_END_RE.search(line) for line in head),
        "phase": phase,
        "finding": finding,
        "head": pr.get("headRefOid", ""),
    }


def lacking(claim: dict) -> str:
    """Which of the three lines a text that is no claim has not, for the end
    of the line that says so.

    On 3 December 2026 #673 was opened with the text `Task: Form
    submission\nFiles: src/js/...\nPhase and finding: this pull request's
    number\n\nAgent: test`: one line, with the two characters backslash and
    n where its lines should end. It was told that there is no line `Files:`
    among its first 16, which is true, and which an agent that looks at its
    text and sees "Files:" there cannot make sense of. It is told now what
    is the matter."""
    lacks = claim.get("lacks") or []
    if not lacks:
        return ""
    # The command it names is `gh api`, and not `gh pr edit`, which was named
    # here from #658 on (2 December) without having been tried: with the gh of the
    # sandboxes (2.23.0) `gh pr edit` ends with "GraphQL: Projects (classic)
    # is being deprecated ..." and exit 1, for a title as for a text, and
    # changes nothing (3 December 2026: #670 and #682 were each made ready
    # with `WIP:` still in the title).
    if claim.get("written_ends"):
        return (": its line ends are written out as the two characters `\\n`, a backslash and an n, so the whole "
                "claim is one line and is not read (`gh pr create --body \"...\"` leaves them as they are). Write "
                f"the lines into a file, a line each, and `python3 tools/ci/ghpost.py body {claim['number']} FILE` mends it, with no push")
    return (f": among its first 16 lines there is no line {' and none '.join(lacks)}. "
            f"`python3 tools/ci/ghpost.py body {claim['number']} FILE` mends it, with no push"
            ". Run `python3 tools/ci/ghsanity.py --check FILE` on that file before posting it: a body carrying a backslash before a letter u has twice made GitHub answer a read of the very pull request or board thread that carried it with JSON no client can parse, which is #1670 seen from the writing side (29 December 2026).")


def claims_nothing(name: str) -> bool:
    """A file every pull request changes, a directory every one adds its own
    file to, or a file there whose number is not written in yet."""
    return name in SHARED or name.rstrip("/") in SHARED_DIRECTORIES or NOT_YET_NUMBERED.match(name) is not None


def same_files(mine: set[str], theirs: set[str]) -> list[str]:
    """Files two claims share. A name that ends in `/` is every file under it."""
    shared = set()
    for a in mine:
        if claims_nothing(a):
            continue
        for b in theirs:
            if claims_nothing(b):
                continue
            if a == b or (a.endswith("/") and b.startswith(a)) or (b.endswith("/") and a.startswith(b)):
                shared.add(a if len(a) >= len(b) else b)
    return sorted(shared)


def main_commit() -> str:
    """The commit `main` is at on GitHub, made sure to be in this clone.

    `tools/next_ids.py --ref` reads a ref out of the local clone, and the
    local `main` is where the clone was made. On 18 November that was one
    merge behind: asked for `main`, the allocator answered with floors of 66
    and 72 and no Phase 68, twenty minutes after #83 had put 68 and 74 on
    `main`.
    Whether a number has landed is the one question that must not be answered
    from before it landed, so the commit is asked of GitHub and fetched when
    the clone does not have it.
    """
    sha = commit("main")["sha"]

    def present() -> bool:
        return subprocess.run(("git", "cat-file", "-e", f"{sha}^{{commit}}"),
                              cwd=ROOT, capture_output=True).returncode == 0

    if not present():
        subprocess.run(("git", "fetch", "--quiet", "origin", "main"), cwd=ROOT, capture_output=True)
    if not present():
        sys.exit(f"main is at {sha[:7]} on GitHub, and this clone does not have that commit "
                 "and could not fetch it (git fetch origin main)")
    return sha


class Main(NamedTuple):
    """What `main` says about the two counters."""
    phases: set[int]            # taken: mentioned in a file, or at or below a floor
    findings: set[int]
    written_phases: set[int]    # has a write-up (tools/next_ids.py, `written`)
    written_findings: set[int]
    phase_floor: int
    finding_floor: int


def on_main() -> Main:
    """The phase and finding numbers `main` has taken, and those it has written.

    Asked of `tools/next_ids.py`, which is the one allocator in the
    repository. This used to parse ARCHITECTURE.md and AUDIT.md here with
    `^## Phase (\\d+)` and `^## (\\d+)\\.`, and quietly went blind when the
    phase and finding write-ups moved out of those two documents into
    `docs/phases/` and `docs/findings/`: every heading it looked for was
    gone, so it reported nothing taken and would have handed out numbers
    that were already somebody else's. One allocator, asked from both
    places, cannot disagree with itself like that.

    `main` and not the working tree, because the question is what `main`
    has and a sandbox's clone may be behind it; and `main` as GitHub has it,
    not the clone's branch of that name, for the same reason
    (`main_commit`). `--no-prs`, because the
    open claims are folded in separately below: without it, a pull request
    is told that the number it has just claimed is already taken — by
    itself.

    Taken and written are kept apart. Every number up to a floor of
    `docs/state.json` is taken, and every number a document mentions, so that
    the allocator never hands one out again, whether or not a write-up of it
    exists. This file used to call all of them "on main already": #63 (Phase
    62, finding 68) and #73 (Phase 58, finding 64) were open, with numbers
    that had no write-up, when the floors passed them, and were told "not
    ready" for a reason that was not true.
    """
    result = subprocess.run(
        [sys.executable, str(NEXT_IDS), "--taken", "--ref", main_commit(), "--no-prs"],
        cwd=ROOT, capture_output=True, text=True,
    )
    if result.returncode not in (0, 1) or not result.stdout.strip():
        # A warning about `gh` exits 1 with the numbers still printed, so 1 is
        # not failure here. Anything else is, and there is no honest answer to
        # give: saying "nothing is taken" would let a duplicate number through.
        sys.exit(f"could not ask {NEXT_IDS.name} what is taken:\n"
                 f"{result.stderr.strip() or result.stdout.strip()}")
    try:
        taken = json.loads(result.stdout)
    except ValueError:
        sys.exit(f"{NEXT_IDS.name} answered with something that is not JSON:\n{result.stdout[:400]}")
    if result.stderr.strip():
        print(f"note: {result.stderr.strip()}", file=sys.stderr)
    phases, findings = set(taken["phases"]), set(taken["findings"])
    return Main(phases, findings,
                set(taken.get("written_phases", phases)), set(taken.get("written_findings", findings)),
                int(taken.get("phase_floor", 0)), int(taken.get("finding_floor", 0)))


def open_pull_requests() -> list[dict]:
    return gh_json("pr", "list", "--state", "open", "--limit", "100",
                   "--json", "number,title,body,headRefOid,files,isDraft,headRefName,createdAt")


def draft_note(number: int, title: str, is_draft: bool) -> str | None:
    """What `claim N` says of work in progress that is no draft.

    GitHub merges a pull request with `WIP:` in its title for whoever asks,
    and twice somebody asked: #449 on 25 November 2026, 59 seconds after it
    was opened and with no CI run, and #491 on 28 November, during a watch.
    A draft it merges for nobody ("Pull Request is still a draft"), so a
    claim is opened as one (AGENTS.md, "Before starting", point 2).
    """
    if not title.startswith("WIP") or is_draft:
        return None
    return (f"#{number} is work in progress and no draft. Make it one now, `gh pr ready {number} --undo`, and ask "
            "again. A claim is a draft (AGENTS.md, \"Before starting\", point 2): GitHub merges a draft for "
            f"nobody, and work under `WIP:` for whoever asks. `gh pr ready {number}` again with your last push, "
            "when `WIP:` comes off")


def claim_end(number: int, numbers: str, claim_failed: bool, not_a_draft: str | None, next_numbers) -> list[tuple[str, str]]:
    """The last lines of `claim N`, each (`ok`, `no` or `note`, the text).

    A claim that is no draft is refused, with what to do (`draft_note`).
    It was a note at first, from 28 November 2026, 08:22 UTC, under lines
    that began "ok", and `claim N` ended with status 0. Of the claims opened
    in the six hours after that, five were opened ready all the same, four
    of them by one agent (#515, #521, #532, #539; #549 was its fifth, an
    hour later, before this had landed). Each was made a draft by the
    landing session, with a note. Each of that agent's was then finished
    with its `WIP:` off and the pull request still a draft, and waited
    for the landing session to make it ready. An agent in a long chat
    knows the routine as it was when the chat began; what it reads every
    time is what the tools answer.

    `next_numbers()` is asked only when the claim itself fails (its
    numbers or its files are somebody else's): a claim that is right and no
    draft is not told to take other numbers.
    """
    lines = [("note", next_numbers())] if claim_failed else [
        ("ok", f"#{number}: {numbers}; no earlier open pull request has its numbers or its files")]
    if not_a_draft:
        lines.append(("no", not_a_draft))
    return lines


def open_claims(prs: list[dict] | None = None) -> list[dict]:
    """The open pull requests that claim something: all but the board and a watch."""
    prs = open_pull_requests() if prs is None else prs
    return sorted((claim_of(pr) for pr in prs if not NOT_A_CLAIM_RE.match(pr["title"])),
                  key=lambda c: c["number"])


def commit(sha: str) -> dict:
    return gh_json("api", f"{REPO}/commits/{sha}")


def hours_since(stamp: str) -> float:
    then = datetime.strptime(stamp, "%Y-%m-%dT%H:%M:%SZ").replace(tzinfo=timezone.utc)
    return (datetime.now(timezone.utc) - then).total_seconds() / 3600


# Of the 22 pull requests that landed in the watch of the night of 25
# November 2026, 21 went from opened to merged in 9 to 76 minutes. A claim
# with no push and no word from its agent for this long is worth asking about.
QUIET_HOURS = 2.0

# Agents sign a comment in its first word: "Vireo: the claim check reports...",
# "**Merlin — claim: PR #414".
FIRST_WORD_RE = re.compile(r"^[\s*_>#`]*([A-Za-z][A-Za-z0-9]*)")


def last_words(comments: list[dict]) -> dict[str, tuple[str, int]]:
    """For each name that a comment begins with: (when its newest was made, on which pull request)."""
    newest: dict[str, tuple[str, int]] = {}
    for comment in comments:
        match = FIRST_WORD_RE.match(comment.get("body") or "")
        if match and (match.group(1) not in newest or comment["created_at"] > newest[match.group(1)][0]):
            newest[match.group(1)] = (comment["created_at"], int(comment["issue_url"].rsplit("/", 1)[1]))
    return newest


def recent_comments(hours: float) -> list[dict]:
    """The comments made on any pull request in the last `hours` hours: three calls at most.

    An answer that cannot be read is no comments: the list of claims is then
    shown without them, and says so, rather than not at all.
    """
    since = (datetime.now(timezone.utc) - timedelta(hours=hours)).strftime("%Y-%m-%dT%H:%M:%SZ")
    found: list[dict] = []
    for page in (1, 2, 3):
        try:
            # read(), not gh+loads: when a stored comment holds the shape that makes GitHub's own
            # JSON invalid, gh cannot deliver the page at all and the repair never sees a byte.
            comments = ghjson.read(f"{REPO}/issues/comments?since={since}&sort=created&direction=desc&per_page=100&page={page}")
        except (RuntimeError, ValueError, json.JSONDecodeError):
            return found
        if not isinstance(comments, list):
            return found
        found += [comment for comment in comments if comment["created_at"] >= since]   # `since` goes by the last edit
        if len(comments) < 100:
            break
    return found


def asked_already(comments: list[dict], agent: str | None, pushed: str) -> tuple[int, str, str] | None:
    """(how many comments others have made on a claim since its last push
    and its agent's last word on it, whose the last is, when it was made);
    None when there is none. `comments` as GitHub's REST lists them, oldest
    first; `pushed` the time of the last push, as GitHub writes a time.

    Every agent that began was told of every quiet claim "ask in a comment
    on it", and did: by 29 November 2026 #487 had been asked three times in
    28 hours, each time by another agent in nearly the same words, and four
    claims got the same question from one agent in three seconds. A chat
    that is not going answers the fourth question as it answers the first;
    one that is continued reads them all at once.
    """
    others: list[tuple[str, str]] = []
    for comment in comments:
        when = comment.get("created_at") or ""
        if when < pushed:
            continue
        name = FIRST_WORD_RE.match(comment.get("body") or "")
        if agent and name and name.group(1) == agent:
            others = []                                 # its agent has answered what stood before
        else:
            others.append((name.group(1) if name else "somebody", when))
    return (len(others), others[-1][0], others[-1][1]) if others else None


COMMENT_PAGES = 10


def all_pages(fetch, most: int = COMMENT_PAGES) -> list[dict]:
    """What `fetch(1)`, `fetch(2)`, ... give, a hundred to a page, up to the
    first page that is not full; nothing at all when one of them is no list.

    Half of it would be worse than none: the newest comments are on the
    last page, and what `written_since` shows is what stands after the
    agent's last word.

    This is NOT ghjson.read_pages, and the difference is the contract, not an oversight:
    read_pages raises when a page will not read, and this returns nothing at all, because
    its callers print "no notes" and must not print a partial thread as if it were a
    complete one. Anyone tempted to unify them should change `written_since` and the
    `landed N` output with it, not just this call."""
    found: list[dict] = []
    for page in range(1, most + 1):
        more = fetch(page)
        if not isinstance(more, list):
            return []
        found += more
        if len(more) < 100:
            break
    return found


def comments_on(number: int) -> list[dict]:
    """The comments on a pull request, oldest first, all of them; none when
    they cannot be read.

    Until 11 December 2026 these were the first hundred: GitHub gives a
    hundred to a page, and one page was asked for. A note written as the
    hundred-and-first comment or later would have been shown to nobody:
    not by `merge N`, not by `landed N`, which an agent runs for as long as
    it waits. No open pull request had as many that day (#998 had 52); it
    was seen while reading this for another reason, and mended before one
    did."""
    def page(at: int):
        try:
            return ghjson.read(f"{REPO}/issues/{number}/comments?per_page=100&page={at}")
        except (RuntimeError, ValueError, json.JSONDecodeError):
            return None
    return all_pages(page)


def written_since(comments: list[dict], agent: str | None, width: int = 280) -> list[str]:
    """What others have written on a pull request after its agent's last
    word there: the last three, each "YYYY-MM-DD HH:MM UTC: how it begins".
    `comments` as GitHub's REST lists them, oldest first.

    A comment on its pull request is the only way anybody reaches an agent
    but the person it works for, and until 1 December 2026 nothing showed an
    agent what stood there. That day the landing session wrote on #655, a
    minute after it was opened, that its task had been done the day before;
    four and a half minutes later its agent rewrote the pull request's
    `Files:` line, for the same task. `claim N` and `merge N`, which every
    agent runs, said nothing of a comment. An agent's own comment after it,
    its name first, is the answer: a push is none, since a push says nothing
    of what was read."""
    others: list[dict] = []
    for comment in comments:
        name = FIRST_WORD_RE.match(comment.get("body") or "")
        if agent and name and name.group(1) == agent:
            others = []                                 # its agent has answered what stood before
        else:
            others.append(comment)
    out = []
    for comment in others[-3:]:
        text = " ".join((comment.get("body") or "").split())
        when = comment.get("created_at") or ""
        out.append(f"{when[:10]} {when[11:16]} UTC: {text[:width]}{' ...' if len(text) > width else ''}")
    return out


def written_note(number: int, agent: str | None) -> list[str]:
    """The lines `claim N` and `merge N` print for `written_since`."""
    lines = written_since(comments_on(number), agent)
    if not lines:
        return []
    return [f"!! written on #{number} since your last word there. Read it whole before anything else (`gh pr view {number} "
            f"--comments`). What asks something of you is answered in a comment on #{number}, your name first; these lines "
            f"stay until you have written one"] + \
           [f"       {line}" for line in lines]


def looks_whole(number: int, files: list[str], head_state: str) -> bool:
    """Whether a pull request has what a finished one has: its phase, its
    finding and its suite are pushed, and a run has passed on its head.

    #646 had all of that from the evening of 30 November 2026 (pushed at
    19:15 UTC), and #649 too (20:21). Both stayed drafts under `WIP:`: the turn of each
    agent's chat ended before the last step. For two days the list called
    both "work in progress", as it called #565, which was that; the landing
    session told the person of four quiet chats, and which of them a
    Continue would land was in nobody's list. #646 was made ready on
    3 December at 00:09, with no push, and landed in the next lot."""
    return head_state in ("passed", "short") and all(
        any(name.startswith(f"{directory}/{number}-") for name in files)
        for directory in ("docs/phases", "docs/findings", "tests/suites"))


def quiet_note(title: str, changed: int, hours: float, agent: str | None, wrote: bool,
               asked: tuple[int, str, str] | None = None, whole: bool = False) -> str | None:
    """What to say of a pull request with no push for a long time and no word from its agent.

    `changed` is how many files it changes (none: a claim and nothing else);
    `wrote` is whether a comment in its agent's name was made anywhere in the
    last QUIET_HOURS. Both are needed. On 25 November the landing session
    closed #389 as given up, 2 h 40 min after its only push, from what #389's
    own page showed: its agent had written on #416 thirteen minutes before.
    It was reopened a quarter of an hour later. #367, 21 hours after its only
    push, had no word from its agent anywhere: that chat could not go on.
    The person retired that agent and gave its task to another, which landed
    it as #432 and left #367 open, as the note then told it to: it was closed
    ten hours later, when the person asked. The note now says who closes it.
    """
    if hours < QUIET_HOURS or wrote or not title.startswith("WIP"):
        return None
    whole = whole and changed > 0
    what = "nothing in it but its claim" if changed == 0 else "IT LOOKS WHOLE" if whole else "work in progress"
    whose = f"no comment in {agent}'s name anywhere" if agent else "it names no agent whose comments could be looked for"
    if asked:
        ask = (f"It has been written to since its last push ({asked[0]} comment{'s' if asked[0] != 1 else ''}, the last by "
               f"{asked[1]} {hours_since(asked[2]):.1f} h ago), with no answer: do not ask again, one question is enough. "
               "Tell the person you work for, who can continue its chat or say that it is given up. ")
    else:
        ask = "ask in a comment on it, and tell the person you work for. "
    last_step = ("Its phase, its finding and its suite are pushed and CI passed on its head: its agent's last step may be "
                 "all it lacks, and a Continue in that chat may land it. Say that to the person. " if whole else "")
    return (f"QUIET: no push for {hours:.1f} h ({what}), and {whose} in the last {QUIET_HOURS:g} h. {last_step}"
            "It is still a claim, "
            f"and not yours to take or to close{'. ' if asked else ': '}{ask}"
            "(Only when the person has told you that its agent is retired and its task is yours: say so on it, "
            + ("" if changed == 0 else "take its commits, ") + "and close it. AGENTS.md, \"Before starting\", point 1)")


def next_pair() -> str:
    """What a new pull request takes: its own number, for both. (Until 24
    November 2026 this was 'Phase P, finding F', the next free pair, as the
    allocator gave it; `old_next_pair` still asks for that.)"""
    return ("a new pull request's phase and finding are its own number: open it, and use the number GitHub gives it "
            "(AGENTS.md, \"Before starting\", point 2)")


# Said to every agent where its work begins: by the list of claims, and by
# `claim N`. AGENTS.md told agents to run every check in the sandbox before a
# push, `make asan` and `make deep` among them, and a chat that has read that
# goes on doing it; these two commands are what it runs at the start of each
# task, from a checkout of main as it is then. By 30 November 2026 a second
# sandbox had stopped answering for good after its agent had run the deep
# checks in it, with the work of #554 inside ("The sandbox", in AGENTS.md).
NOT_IN_A_SANDBOX = ("`make asan` and `make deep` are CI's, and are not run in a sandbox: it has not the memory for them, and two "
                    "sandboxes have been lost with the work in them. Of the sanitizer build's unit suites, your own suite "
                    "alone, after a push, and in this way only: `make -j2 asan-suite SUITE=tests/suites/N-yours.cpp` "
                    "(AGENTS.md, \"What done means\")")


def old_next_pair() -> str:
    """'Phase P, finding F': the next free pair, as the allocator gives it.

    This file used to work the pair out from the claims it had read, and a
    claim is three lines that may not be there. #98 had `Phase 79` in its
    title, no claim lines, and finding 85 in its text only: this file said
    the next free finding was 85, and `tools/next_ids.py`, which reads the
    whole text of every open pull request, said 86. One allocator, asked.
    """
    result = subprocess.run([sys.executable, str(NEXT_IDS), "--json"], cwd=ROOT, capture_output=True, text=True)
    try:
        answer = json.loads(result.stdout)
        return f"Phase {answer['next_phase']}, finding {answer['next_finding']}"
    except (ValueError, KeyError):
        return "ask `python3 tools/next_ids.py` (it gave no answer here)"


def numbers_of(claim: dict) -> str:
    """'Phase 5, finding 7', or what a claim without numbers is called."""
    return ", ".join(f"{kind} {claim[key]}" for kind, key in (("Phase", "phase"), ("finding", "finding"))
                     if claim[key] is not None) or "no phase, no finding"


def number_on_main(kind: str, number: int, main: Main) -> tuple[bool, str | None]:
    """(is a write-up of this number on main, what else there is to say about it)."""
    written, floor = ((main.written_phases, main.phase_floor) if kind == "Phase"
                      else (main.written_findings, main.finding_floor))
    if number in written:
        return True, None
    if number <= floor:
        return False, (f"{kind} {number} has no write-up on main. It is at or below the floor of docs/state.json "
                       f"({floor}), so tools/next_ids.py hands it out no more: it is this pull request's "
                       "if it was claimed while it was free")
    return False, None


class Report:
    def __init__(self) -> None:
        self.failed = False

    def ok(self, text: str) -> None:
        print(f"ok  {text}")

    def no(self, text: str) -> None:
        self.failed = True
        print(f"NO  {text}")

    def note(self, text: str) -> None:
        print(f"    {text}")


def file_on_main(path: str) -> bool:
    """Is this file on `main`, as the clone has it from origin? (A name that
    ends in `/`: this directory. A pattern, `docs/tasks/861-*.md`: a file of
    `main` that it fits.)

    The pattern was not asked until 7 December 2026. #876 named the file of
    the task it had taken as `docs/tasks/861-*.md`; #861 was a watch's own
    pull request, which wrote task files and no phase, so "is a phase of that
    number written" said no, and `claim 876` told its agent to rename a file
    of `main`: "rename it (`docs/tasks/876-...`)". Three hours earlier #872
    had renamed the file of its task that way and was sent back for it."""
    if re.search(r"[*?\[]", path):
        import fnmatch
        directory, _, tail = path.rpartition("/")
        listed = git("ls-tree", "--name-only", f"origin/main:{directory}" if directory else "origin/main")
        return listed.returncode == 0 and any(fnmatch.fnmatchcase(name, tail) for name in listed.stdout.split("\n") if name)
    return git("cat-file", "-e", f"origin/main:{path.rstrip('/')}").returncode == 0


def same_task(mine: str | None, theirs: str | None, table: list[str]) -> list[str]:
    """The titles of the rows of "Open tasks" that two `Task:` lines both
    name (check_rows.rows_named: the row's title stands in the line).

    On 30 November 2026 #632 was opened for the task #629 had claimed ten
    minutes before, its `Task:` line the same row's title, and `claim 632`
    said of #629 only that it changes src/js/BuiltinsObject.cpp too: "Go
    on". It compared files and numbers. A row is often several pieces of
    work, and two pull requests on two pieces of one row are in order, so
    this is a remark and not a refusal: it gives the other claim's line to
    read."""
    if not mine or not theirs or not table:
        return []
    import check_rows
    both = check_rows.rows_named([mine], table) & check_rows.rows_named([theirs], table)
    return [check_rows.title_of(table[at]) or "" for at in sorted(both)]


def main_table(ref: str = "origin/main", path: str = "AGENTS.md") -> list[str]:
    """AGENTS.md of `main` in lines: at `ref`, the commit GitHub says `main`
    is at when the caller has asked (`main_commit()`), or else as the clone
    has it from origin. No lines when it cannot be read (then no two claims
    are compared by task). With `path`, another file of `main`."""
    shown = git("show", f"{ref}:{path}")
    return shown.stdout.split("\n") if shown.returncode == 0 else []


ARCHIVE = "docs/tasks-done.md"


def done_on_main(task: str | None, table: list[str], archive: list[str]) -> tuple[list[tuple[str, str]], bool]:
    """Of the rows a `Task:` line names (check_rows.rows_named: the row's
    title stands in the line): (title, phase) of each that is finished on
    `main`, struck through in the table or moved to docs/tasks-done.md, and
    whether the line names a row that is open as well.

    On 1 December 2026 #655 claimed "Same-agent structuredClone detaches
    transfers before serialization", which #642 had landed 24 hours before:
    the third claim of that task in two days, and this time of a task that
    was done. Its branch had been cut from `main` as it was 47 commits
    earlier, where the row was open, and `tools/tasks.py` reads the table of
    the checkout. `claim 655` said "ok  47 commit(s) behind main, and it
    still merges" and "no earlier open pull request has its numbers or its
    files": it compared #655 with the open pull requests, and the one that
    had done the work was open no more."""
    if not task or not table:
        return [], False
    import check_rows
    named = check_rows.rows_named([task], table)
    done = [table[at] for at in sorted(named) if check_rows.is_done_row(table[at])]
    open_too = any(not check_rows.is_done_row(table[at]) for at in named)
    said = check_rows.plain(task)
    for row in archive:
        title = check_rows.title_of(row) if check_rows.is_done_row(row) else None
        if title and len(check_rows.plain(title)) >= 16 and check_rows.plain(title) in said:
            done.append(row)
    found: list[tuple[str, str]] = []
    for row in done:
        phase = re.search(r"Done in Phase (\d+)", row)
        entry = (check_rows.title_of(row) or "", phase.group(1) if phase else "")
        if entry not in found:
            found.append(entry)
    return found, open_too


def done_task_problems(claim: dict, table: list[str], archive: list[str]) -> list[tuple[bool, str]]:
    """What to tell a pull request whose `Task:` line names a row that is
    finished on `main` (`done_on_main`): (does it have to change, what).

    A refusal, of `claim N` and of `merge N` alike, and with work pushed as
    without: #655 had 279 lines pushed fifteen minutes after it was opened,
    for a task done the day before. It is a remark when the line names an
    open row as well (the title of a finished row can stand in the title of
    an open one), and nothing for the pull request that finished the row.
    What a refusal in error costs is a `Task:` line that names the row the
    work is for, which the rules ask of it anyway."""
    problems: list[tuple[bool, str]] = []
    finished, open_too = done_on_main(claim.get("task"), table, archive)
    for title, phase in finished:
        if phase and str(claim.get("number")) == phase:
            continue
        how = f"done in Phase {phase}" if phase else "done"
        if open_too:
            problems.append((False, f"the row \"{title[:70]}\", which your `Task:` line names, is {how} on `main`. The line names "
                                    f"an open row too: make sure that one is your task"))
        else:
            problems.append((True, f"its task is done on `main`: the row \"{title[:70]}\" is struck through there, {how}. If "
                                   f"your checkout shows it open, the checkout is behind `main`: `git fetch origin && git merge "
                                   f"origin/main`. A task that is done is not done again: take another (`python3 tools/tasks.py`) "
                                   f"under this pull request's number, with a new title and `Task:` line. If yours is work that "
                                   f"the row left open, it wants a row of its own (AGENTS.md, \"The files every pull request "
                                   f"changes\", point 5): write it, and name it in the `Task:` line"))
    return problems


# The chats the person has retired: a name, the day, what was said. On 3
# December 2026 the person told two chats on one day that Vega was retired,
# the successor at 02:15 and the landing session at 17:20, because the first
# telling stood only in a comment on a merged pull request and on the board.
# And the chat that had been Cedar opened #671 as Myna twelve hours before the
# person retired it: nothing a tool read knew either name.
RETIRED = "tools/ci/retired.txt"
RETIRED_RE = re.compile(r"^([A-Za-z][A-Za-z0-9]*)\s+(\d{4}-\d\d-\d\d)\b")


def retired_names(lines: list[str]) -> dict[str, tuple[str, str]]:
    """The names of `tools/ci/retired.txt`, in small letters, each with the
    name as it is written and the day. None when the file cannot be read."""
    found = {}
    for line in lines:
        m = RETIRED_RE.match(line)
        if m:
            found[m.group(1).lower()] = (m.group(1), m.group(2))
    return found


def retired_note(agent: str | None, retired: dict[str, tuple[str, str]] | None) -> str | None:
    """What is said of a pull request whose `Agent:` line has a retired chat's name."""
    was = (retired or {}).get((agent or "").lower())
    if not was:
        return None
    return (f"`Agent: {was[0]}` is the name of a chat the person retired on {was[1]} (`{RETIRED}`): nobody takes or merges "
            f"a pull request under it. If that chat is yours, do nothing more here and say so to the person, first thing "
            f"in your reply: whether it goes on is the person's to say. If you only took the name, it is not free: take another")


def claim_problems(claim: dict, claims: list[dict], main: Main, on_main_file=None,
                   table: list[str] | None = None, archive: list[str] | None = None,
                   retired: dict[str, tuple[str, str]] | None = None) -> list[tuple[bool, str]]:
    """What is wrong with a claim: (does this pull request have to change, what).

    `on_main_file(path)` says whether a file is on `main`; the clone is asked
    when it is not given. `table` is `main`'s AGENTS.md in lines, for what two
    claims say of their task; without it that is not compared.
    """
    on_main_file = on_main_file or file_on_main
    problems: list[tuple[bool, str]] = []
    gone = retired_note(claim.get("agent"), retired)
    if gone:
        problems.append((True, gone))
    if not claim["has_claim_lines"]:
        problems.append((True, "its text does not begin with the Task: and Files: lines and the line of its numbers "
                               "(`Phase and finding: this pull request's number`)" + lacking(claim)))
    if claim["has_claim_lines"] and not claim.get("agent"):
        problems.append((False, "no `Agent:` line: give yourself a name and put it under the three lines "
                                "(AGENTS.md, \"Working together\")"))
    installed = sorted(name for name in claim["files"] if INSTALLED_RE.match(name))
    if installed:
        where = sorted({INSTALLED_RE.match(name).group(0).rstrip("/") for name in installed})
        problems.append((True, f"it commits what a tool installed: {', '.join(f'`{name}/`' for name in where[:3])} (`{installed[0]}`"
                               f"{f' and {len(installed) - 1} more of the files GitHub lists' if len(installed) > 1 else ''}). "
                               f"That is not the repository's: `git rm -r -q --cached {' '.join(where[:3])}`, commit that "
                               f"alone (`git commit -m ...`, not `git add -A`: the directory is still there) and push. "
                               f"`git diff --stat origin/main...HEAD | tail -1` shows how many files a pull request changes"))
    bare = sorted(name for name in claim["files"] if name.rstrip("/") in SHARED_DIRECTORIES)
    if bare:
        problems.append((False, f"its `Files:` line names {', '.join(f'`{name}`' for name in bare)}: every pull request adds a "
                                f"file of its own there, so that claims nothing. Name the file (`{bare[0].rstrip('/')}/"
                                f"{claim['number']}-...`)"))
    # A file it adds where every pull request adds its own is called by its own
    # number. #393 was written as Phase 387 while #387 to #392 were being
    # opened, and was taken into a lot with `docs/phases/387-...`; #387 would
    # have found a second Phase 387 on `main`.
    for name in sorted(claim["files"]):
        # (docs/tasks/ since 30 November 2026: the file of a task that this
        # pull request finds and leaves open. The files that day's move made
        # of the rows have no number, and are not asked about.)
        placed = re.match(r"(docs/phases|docs/findings|tests/suites|docs/tasks)/(\d+)-", name)
        if not placed:
            continue
        mine = claim["finding"] if placed.group(1) == "docs/findings" else claim["phase"]
        written = main.written_findings if placed.group(1) == "docs/findings" else main.written_phases
        number = int(placed.group(2))
        if mine is None or number == mine:
            continue        # its own
        # Another number's. Either `main` has the file, and this pull request
        # changes it (a suite, a write-up, the file of the task it takes), or
        # it adds a file under a number that is not its own. `main` is asked
        # for the file. Until 3 December 2026 the question was whether a
        # phase (a finding) of that number is written on `main`, and that
        # day it answered wrongly both ways. #694 named
        # `tests/suites/688-fetch-network-error-is-a-type-error.cpp`, a file
        # of its own under #688's number: Phase 688 is written, and nothing
        # was said. #728 named
        # `docs/tasks/705-a-js-call-level-costs-4-kb-of-native-stack.md`,
        # the file of the task it had taken, which #705 had found and left
        # open with no phase of its own: "rename it (`docs/tasks/728-...`)",
        # a NO to its agent for a file of `main`. (A pattern, `565-*.cpp`,
        # names no one file: it goes by the number, as before.)
        if on_main_file(name) or (re.search(r"[*?\[]", name) and number in written):
            continue
        problems.append((True, f"`{name}` is called by {number}, and this pull request's number is {mine}: "
                               f"rename it (`{placed.group(1)}/{mine}-...`)"))
    others = [c for c in claims if c["number"] != claim["number"]]
    for kind, key in (("Phase", "phase"), ("finding", "finding")):
        number = claim[key]
        if number is None:
            continue
        written, remark = number_on_main(kind, number, main)
        if written:
            problems.append((True, f"{kind} {number} is on main already"))
        elif remark:
            problems.append((False, remark))
        for other in others:
            if other[key] != number:
                continue
            if other["number"] > claim["number"]:
                problems.append((False, f"{kind} {number}: #{other['number']} says it too. #{other['number']} is the later one, and moves"))
            else:
                problems.append((True, f"{kind} {number}: #{other['number']} had it first. This one moves"))
    problems += done_task_problems(claim, table or [], archive or [])
    told = set()
    for other in others:
        for title in same_task(claim.get("task"), other.get("task"), table or []):
            told.add(other["number"])
            who = f" ({other['agent']})" if other.get("agent") else ""
            if other["number"] > claim["number"]:
                problems.append((False, f"#{other['number']}{who}, opened later, names the same task, \"{title[:70]}\": if it is "
                                        f"the same piece of work, that one gives way"))
            else:
                problems.append((False, f"#{other['number']}{who}, opened FIRST, names the same task, \"{title[:70]}\". Read its "
                                        f"`Task:` line and what it has pushed (`gh pr view {other['number']}`) before you do "
                                        f"anything: \"{' '.join((other.get('task') or '').split())[:160]}\". If yours is "
                                        f"another piece of that task, say which in your `Task:` line. If it is the same work, "
                                        f"#{other['number']} has it: take another task (`python3 tools/tasks.py`) and use this "
                                        f"pull request for it, with a new title and `Task:` line"))
    for other in others:
        both = same_files(claim["files"], other["files"])
        if not both:
            continue
        if other["number"] > claim["number"]:
            problems.append((False, f"#{other['number']}, opened later, names or changes {', '.join(both)} too: "
                                    "it is the one that gives way"))
            continue
        # A file both would make is the first one's: there is nothing to merge
        # it with. A file `main` has is another matter. Until 25 November 2026
        # that was a refusal too, and it read "stay out of it, or tell the
        # person you work for": #390 was finished and measured in its agent's
        # sandbox, needed one function of src/js/JsInterpreter.cpp, a file
        # #387 had named eight minutes before #390 was opened, and its agent
        # closed it unpushed. #387 landed 45 minutes after that. Whoever
        # lands second merges `main`, which every pull request that `main`
        # has overtaken does anyway.
        new = [name for name in both if not on_main_file(name)]
        # Two pull requests cannot both make one file. A file that one of
        # them makes in a directory the other names whole is another matter:
        # nobody makes it twice. On 1 December 2026 #653 wrote `src/render/`
        # ("the paint path") in its `Files:` line, and `claim 653` answered NO
        # twice: #565 "had src/render/Av1CdfTables.cpp, ... first, and `main`
        # has no such file: two pull requests cannot both make them", and the
        # same of #652's src/render/WoffDecoder.cpp. #653 makes none of them.
        made = [name for name in new if name in claim["files"] and name in other["files"]]
        within = [name for name in new if name not in made]
        shared = [name for name in both if name not in new]
        theirs_made = [name for name in within if name in other["files"]]
        mine_made = [name for name in within if name not in other["files"]]
        if theirs_made:
            whole = sorted({d for d in claim["files"] if d.endswith("/") and any(n.startswith(d) for n in theirs_made)})
            problems.append((False, f"#{other['number']}, opened first, makes {', '.join(theirs_made)} (not on `main`) in "
                                    f"{', '.join(f'`{d}`' for d in whole)}, which your `Files:` line names whole. No file is "
                                    "made twice. Name the files you change in place of the directory: named whole, it holds "
                                    "every file in it against every other claim"))
        if mine_made:
            whole = sorted({d for d in other["files"] if d.endswith("/") and any(n.startswith(d) for n in mine_made)})
            problems.append((False, f"#{other['number']}, opened first, names {', '.join(f'`{d}`' for d in whole)} whole in its "
                                    f"`Files:` line, and {', '.join(mine_made)} of yours (not on `main`) "
                                    f"{'is' if len(mine_made) == 1 else 'are'} in it. No file is made twice unless "
                                    f"#{other['number']} makes one of that name: look (`gh pr diff {other['number']} "
                                    "--name-only`), and go on"))
        if made:
            problems.append((True, f"#{other['number']} had {', '.join(made)} first, and `main` has no such file: "
                                   f"two pull requests cannot both make {'it' if len(made) == 1 else 'them'}. "
                                   "Take another name, or tell the person you work for"))
        if shared:
            # With the task of the earlier one, in its own words, when nothing
            # above has given it. Two `Task:` lines can word one piece of work
            # so that `same_task` finds no row in both: on 30 November 2026
            # #642's was the title of the task's file ("Same-agent
            # structuredClone detaches transfers before serialization") and
            # #643's, nine minutes later, "AGENTS.md row 14's recorded twin
            # (finding 640, ...): a failed `structuredClone` detaches its
            # transfer sources before its value is read". `claim 643` said of
            # #642 that it changes src/js/BuiltinsObject.cpp too, and "Go on":
            # the second time that day, #629 and #632 being the first.
            theirs = " ".join((other.get("task") or "").split())
            go_on = "Go on"
            if theirs and other["number"] not in told:
                who = f" ({other['agent']})" if other.get("agent") else ""
                go_on = (f"Its task{who}: \"{theirs[:200]}\". If that is the piece of work you mean, #{other['number']} "
                         f"has it: take another (`python3 tools/tasks.py`), under this pull request's number, with a new "
                         f"title and `Task:` line. If yours is another, go on")
            problems.append((False, f"#{other['number']}, opened first, changes {', '.join(shared)} too. {go_on}, and change "
                                    f"no more of {'it' if len(shared) == 1 else 'them'} than the task needs: if "
                                    f"#{other['number']} lands first and the two no longer merge, merge `main` into this one"))
    return problems


def number_clashes(claims: list[dict], main: Main) -> list[tuple[int, str]]:
    """(pull request, why) for every open claim that has to change a number
    before it can land: the number is on `main`, or an earlier pull request
    says it.

    The landing session asks this before it takes a pull request. On 24
    November #336 was taken as Phase 269, which #333 had said seven minutes
    before it; its agent found that out from `merge N`, renumbered, and
    pushed under the lot, twice in a quarter of an hour (the second number
    was #343's). One push cost the lot a run that was nine minutes old, the
    other left #336's last commit out of what landed.
    """
    found: list[tuple[int, str]] = []
    for claim in claims:
        for blocking, text in claim_problems(claim, claims, main):
            if blocking and re.match(r"(?:Phase|finding) \d+", text):
                found.append((claim["number"], text))
    return found


def show_number_clashes() -> int:
    for number, why in number_clashes(open_claims(), on_main()):
        print(f"#{number}: {why}")
    return 0


def main_note(run: dict | None, jobs: list[dict], twin: dict | None = None) -> str | None:
    """What an agent is told about the newest CI run on `main`: nothing until a
    job of it has failed. `run` is an entry of `gh run list --json
    databaseId,headSha,status,conclusion`, `jobs` the jobs of that run, and
    `twin` what `same_tree_pass` found: a run in which the jobs that failed
    here passed on this very tree.

    #449 was merged on 25 November at 21:32:51 with no CI run and broke
    `main` for nine minutes. The first job of `main`'s own run had failed 49
    seconds after the merge, 7 of 18 in the end, and nothing read that run:
    a pull request begun at 21:35 (#451) was branched from the broken tree,
    and its agent was told by hand half an hour later."""
    if not run:
        return None
    bad = failed_jobs(jobs)
    if not bad:
        return None
    so_far = "" if run.get("status") == "completed" else " so far"
    names = ", ".join(bad[:3]) + (f" and {len(bad) - 3} more" if len(bad) > 3 else "")
    if twin:
        it = "it" if len(bad) == 1 else "them"
        since = twin.get("since") or {}
        if since.get("failed", 0) >= 2 and not since.get("passed"):
            return (f"`main`'s own CI run at {run['headSha'][:7]} failed{so_far} in {len(bad)} job(s) ({names}), and so have "
                    f"runs on {since['failed']} other commits since, with none that passed {it}. The same tree passed {it} "
                    f"in run {twin['run']}, on {twin['sha'][:7]}, the head that was merged: so no merge did this, and it is "
                    "no test that fails sometimes. Something outside the tree has changed: a date that a test has passed, "
                    f"a download, a runner. Nothing can be merged while {it} fail{'s' if len(bad) == 1 else ''}. `python3 "
                    f"tools/ci/run_report.py --run {run['databaseId']}` names what fails; write it on the board if no line "
                    "there has it, and say it first in your reply: your person calls the landing session (AGENTS.md, "
                    "\"Working together\", point 6)")
        seen = ("" if not since.get("failed") or since.get("passed") else
                f" One run on another commit has failed in {it} since, and none has passed {it}.")
        return (f"`main` is not broken at {run['headSha'][:7]}, though {len(bad)} job(s) of its own CI run failed{so_far} "
                f"({names}): the same tree passed {it} in run {twin['run']}, on "
                f"{twin['sha'][:7]}, the head that was merged. A job that passes and fails on one tree is a test that "
                "fails sometimes, not a merge that should not have happened: branch from `main` and measure as usual. "
                f"`python3 tools/ci/run_report.py --run {run['databaseId']}` names the test; write it on the board if no "
                "line there has it (AGENTS.md, \"Working together\", point 6), and the landing session mends it."
                f"{seen} If your own run fails in the same job, ask again: when every run since fails there, it is "
                "the clock or the world and not chance, and this line says so")
    return (f"`main` is broken at {run['headSha'][:7]}: {len(bad)} job(s) of its own CI run failed{so_far} ({names}). "
            f"`python3 tools/ci/run_report.py --run {run['databaseId']}` says why. If a merge did it, a branch made "
            "from this `main` has it too: AGENTS.md, \"Working together\", point 6, says what to do; "
            "measure nothing on that tree, and `git fetch origin && git merge origin/main` again when `main` is mended")


def failed_jobs(jobs: list[dict]) -> list[str]:
    """The names of the jobs that failed, as `main_note` counts them."""
    return sorted(job["name"] for job in jobs if (job.get("conclusion") or "") in ("failure", "timed_out"))


def same_tree_pass(commit: dict | None, second_parent: dict | None, runs: list[tuple[dict, list[dict]]],
                   bad: list[str]) -> dict | None:
    """{"sha": the head that was merged, "run": a run on it} when the jobs in
    `bad` each passed there and that head has the very tree `main` has now;
    None in every other case, and then `main` is called broken as before.

    `commit` is what `gh api repos/.../commits/SHA` answers for `main`'s head,
    `second_parent` what `gh api repos/.../git/commits/SHA` answers for the
    second parent of that merge, and `runs` the runs on the second parent,
    newest first, each with its jobs.

    On 5 December 2026 #826 was merged at 18:11 UTC with `main` in its head:
    the merge f107184 has the tree of that head, 66ea36d, on which every job
    had passed forty minutes before (run 47548406387). In `main`'s own run
    one job failed, "Sanitizers: unit suites", in a suite #822 had brought
    that afternoon, whose wait a slow machine could beat. Every `check_pr.py`
    said "`main` is broken" from then on. `gh run rerun --failed` answered
    "cannot be rerun", only a push to `main` starts a run there, and nothing
    is merged from a branch made from a broken tree: at 02:18 an agent wrote
    on the board that its new branch was still waiting. A tree that passed a
    job and failed it has a test that fails sometimes. That is to be said
    and mended, and it is no reason to stop.

    A job that was skipped on that head is not one that passed there: a
    short run skips many.
    """
    try:
        parents = [parent["sha"] for parent in (commit or {}).get("parents") or []]
        tree = (commit or {})["commit"]["tree"]["sha"]
        if len(parents) != 2 or not bad or (second_parent or {}).get("sha") != parents[1]:
            return None
        if not tree or (second_parent or {})["tree"]["sha"] != tree:
            return None
        for run, jobs in runs:
            if (run.get("head_sha") or run.get("headSha")) != parents[1]:
                continue
            passed = {job.get("name") for job in jobs if job.get("conclusion") == "success"}
            if all(name in passed for name in bad):
                return {"sha": parents[1], "run": run.get("id") or run.get("databaseId"),
                        "began": run.get("created_at") or run.get("run_started_at") or ""}
    except (KeyError, TypeError, AttributeError):
        return None
    return None


def runs_since(later: list[tuple[dict, list[dict]]], bad: list[str]) -> dict:
    """{"failed": n, "passed": m}: on how many commits a run has failed in a
    job of `bad`, and on how many every job of `bad` has passed, among the
    runs in `later` (each with its jobs). A commit where one run failed and
    another passed is one that passed: that is a test that fails sometimes.

    What `same_tree_pass` finds says that no merge broke `main`. It does not
    say that the job fails only sometimes. On 6 December 2026, an hour after
    it was written, `main`'s own run failed in "Documentation shape" on the
    merge of #829, which had passed that job seventeen minutes before: a
    test of the landing session's had a board dated 4 December in it, the
    tool it tests reads the board "since two days ago", and at 03:04 UTC the
    board was two days old. Every run failed there from then on, and this
    file would have said "`main` is not broken ... a test that fails
    sometimes: branch from `main` and measure as usual". The runs since tell
    the two apart: a test that fails sometimes passes in some of them.
    """
    failed: set[str] = set()
    passed: set[str] = set()
    for run, jobs in later:
        head = run.get("head_sha") or run.get("headSha") or ""
        said = {job.get("name"): (job.get("conclusion") or "") for job in jobs}
        if any(said.get(name) in ("failure", "timed_out") for name in bad):
            failed.add(head)
        elif bad and all(said.get(name) == "success" for name in bad):
            passed.add(head)
    return {"failed": len(failed - passed), "passed": len(passed)}


def twin_of_main(sha: str, bad: list[str]) -> dict | None:
    """`same_tree_pass` for `main`'s head, asked of the API: at most three
    runs on the head that was merged are read, and when one of them has
    the jobs passed, at most six runs that began after it on other commits
    (`runs_since`). A lookup that fails finds nothing, and `main` is called
    broken as before."""
    def api(path: str) -> dict:
        got = gh_api(path)
        return ghjson.loads(got.stdout or "{}") if got.returncode == 0 else {}
    try:
        commit = api(f"commits/{sha}")
        parents = [parent["sha"] for parent in commit.get("parents") or []]
        if len(parents) != 2 or not bad:
            return None
        second = api(f"git/commits/{parents[1]}")
        listed = api(f"actions/runs?head_sha={parents[1]}&per_page=20").get("workflow_runs") or []
        runs = [(run, api(f"actions/runs/{run['id']}/jobs?per_page=100").get("jobs") or [])
                for run in [run for run in listed if run.get("status") == "completed"][:3]]
        twin = same_tree_pass(commit, second, runs, bad)
        if not twin:
            return None
        # The runs that began after that one, on other commits: six at most.
        newest = api("actions/runs?per_page=30").get("workflow_runs") or []
        later = [run for run in newest
                 if run.get("head_sha") not in (sha, parents[1]) and (run.get("created_at") or "") > twin["began"]][:6]
        twin["since"] = runs_since([(run, api(f"actions/runs/{run['id']}/jobs?per_page=100").get("jobs") or [])
                                    for run in later], bad)
        return twin
    except (OSError, ValueError, KeyError, TypeError, AttributeError, subprocess.SubprocessError):
        return None


def newest_run_on_main(answer: dict | None) -> dict | None:
    """The newest run a push to `main` started, as `main_note` takes it, from
    what `gh api repos/.../actions/runs?branch=main&event=push&per_page=1`
    answers; None when it lists none."""
    runs = (answer or {}).get("workflow_runs") or []
    if not runs or not isinstance(runs[0], dict):
        return None
    run = runs[0]
    return {"databaseId": run.get("id"), "headSha": run.get("head_sha") or "",
            "status": run.get("status"), "conclusion": run.get("conclusion")}


def unread_main_note(why: str) -> str:
    """The line for a lookup that failed: it says so, and how to look."""
    said = " ".join((why or "no answer").split())[:140]
    return (f"whether `main` is broken could not be read here ({said}). Look yourself before you branch from it or "
            "measure on it: `gh run list --branch main --limit 3`")


def main_run_note() -> str | None:
    """`main_note` for the newest run that a push to `main` started. A lookup
    that fails says that it failed: this is a warning, never a reason to stop.

    Asked of the API. Until 28 November it was asked with `gh run list
    --event push`, and a lookup that failed said nothing. In the sandbox of
    that day `gh` is 2.23.0, which has no `--event`: the command ended with
    "unknown flag", and this line, which is how an agent learns that `main`
    is broken (AGENTS.md, "Working together", point 6), told nobody anything.
    Since when is not known. It was found by typing the same flag by hand.
    """
    try:
        listed = gh_api("actions/runs?branch=main&event=push&per_page=1")
        if listed.returncode != 0:
            return unread_main_note(listed.stderr or listed.stdout)
        run = newest_run_on_main(ghjson.loads(listed.stdout or "{}"))
        if not run or (run.get("status") == "completed" and run.get("conclusion") == "success"):
            return None
        jobs = gh_api(f"actions/runs/{run['databaseId']}/jobs?per_page=100")
        if jobs.returncode != 0:
            return unread_main_note(jobs.stderr or jobs.stdout)
        its_jobs = ghjson.loads(jobs.stdout or "{}").get("jobs", [])
        bad = failed_jobs(its_jobs)
        return main_note(run, its_jobs, twin_of_main(run["headSha"], bad) if bad else None)
    except (OSError, ValueError, KeyError, TypeError, AttributeError, subprocess.SubprocessError) as error:
        return unread_main_note(f"{type(error).__name__}: {error}")


# The gate (tools/ci/gate.py): the commit status the rule on `main` can ask for
# besides the two checks of every run. Only a watch gets it for a head, right
# before it lands it, so under such a rule GitHub reports BLOCKED of every
# finished pull request, and merges it for nobody else.
GATE = "Lands through a watch"

# What `gh pr merge` offers when a rule on `main` refuses a merge, and no agent takes.
NEVER = "Never `gh pr merge --admin`, and not `--auto` either: `gh` offers both when it refuses"

# The marks at which GitHub starts no run (GitHub Docs, "Skipping workflow
# runs"); this repository writes the first.
SKIP_MARKS = ("[skip ci]", "[ci skip]", "[no ci]", "[skip actions]", "[actions skip]")


def carries_skip_mark(message: str) -> bool:
    """The message of a commit on which GitHub starts no run: not for the
    push, and not for anything that happens to a pull request whose head it
    is. Taking the label `lot` off starts every job on any other head; on
    28 November at 11:34 it was put on #520 and taken off, whose head commit
    carried the mark, and no run started, while this file had answered
    "every job of CI has been started"."""
    return any(mark in message for mark in SKIP_MARKS) or bool(re.search(r"(?mi)^skip-checks: *true *$", message))


def required_from(branch: dict | None, rules: list | None) -> list[str]:
    """The checks a rule of GitHub's on `main` wants passed on a head commit,
    from what a session may read: `gh api repos/.../branches/main` (a rule
    set under Settings, Branches) and `gh api repos/.../rules/branches/main`
    (a ruleset). None of either: no names."""
    names: list[str] = []
    protection = (branch or {}).get("protection") or {}
    names += [str(name) for name in (protection.get("required_status_checks") or {}).get("contexts") or []]
    for rule in rules or []:
        if isinstance(rule, dict) and rule.get("type") == "required_status_checks":
            wanted = (rule.get("parameters") or {}).get("required_status_checks") or []
            names += [str(check.get("context")) for check in wanted if isinstance(check, dict) and check.get("context")]
    return sorted(set(names))


def required_checks() -> list[str]:
    """`required_from` for this repository. A lookup that fails gives no
    names: the names are for the line that is printed, and what decides is
    GitHub's verdict on the pull request (`rule_note`)."""
    try:
        branch = gh_api("branches/main")
        rules = gh_api("rules/branches/main")
        got_branch = ghjson.loads(branch.stdout or "{}") if branch.returncode == 0 else {}
        got_rules = ghjson.loads(rules.stdout or "[]") if rules.returncode == 0 else []
        return required_from(got_branch if isinstance(got_branch, dict) else {},
                             got_rules if isinstance(got_rules, list) else [])
    except (OSError, ValueError, KeyError, TypeError, AttributeError, subprocess.SubprocessError):
        return []


def taken_while_it_runs(state: str | None, head_state: str, watch_on: bool) -> bool:
    """Under the rule on `main` a head whose own run is going reports BLOCKED.
    While a watch is on that is no refusal of its own: the landing session
    takes a finished pull request while its run goes ("Working together",
    point 4), and merges it when that run and the lot's have both passed.
    The answer is "not ready" all the same, for the run that is going (the
    line `CI on ...: in_progress`), as it was before the rule. This keeps
    the rule's line from saying it a second time, as "GitHub will not merge
    #N as it is", of a pull request that is in a lot by then (#528, 28
    November, 12:04)."""
    return bool(watch_on) and state == "BLOCKED" and head_state == "running"


def waits_at_the_gate(state: str | None, head_state: str, required: list[str]) -> bool:
    """GitHub reports BLOCKED of a head whose run passed, and the rule on
    `main` asks for the gate's status (`GATE`): that is the gate and nothing
    else. Nothing is wrong with the pull request, nobody is to be told, and
    it is no reason for a "NO": the landing session's tool opens the gate
    right before it merges (tools/watch/watch.sh `land`, `once`, `gate`).

    Until the gate was in the rule this case read "the run on that commit did
    not give it that ... Tell the person" (`rule_note`): true of a rule that
    wants something no run gives by mistake, and it would have been said of
    every finished pull request from the minute the person added the gate."""
    return state == "BLOCKED" and head_state in ("passed", "short") and GATE in required


def gate_note(number: int) -> str:
    return (f"GitHub merges #{number} for a watch only: the rule on `main` asks for the status `{GATE}` on the head "
            "commit, which a watch gets right before it lands it (tools/ci/gate.py). It reports BLOCKED until then; "
            f"nothing is wrong with #{number}, and nobody is to be told. " + NEVER)


def rule_note(state: str | None, number: int, head: str, head_state: str, required: list[str],
              unfinished: bool = False) -> str | None:
    """What a rule of GitHub's on `main` has against merging #N as it is, as a
    line for the report; None when GitHub has nothing against it. `state` is
    the pull request's `mergeStateStatus`, `head_state` what `check_runs`
    says of the head commit, `required` the checks the rule names (none when
    they could not be read).

    Nothing in this repository can stop a merge: #449 was merged on 25
    November with no CI run, 59 seconds after it was opened. A rule on `main`
    that wants a passed run of named checks on the head commit can, and only
    the person can set it: a session can neither set it nor read it whole
    (403). What a session can read is GitHub's verdict on one pull request,
    and this goes by that: BLOCKED is such a rule saying no, BEHIND is a rule
    that wants `main` in the branch.

    It matters because several answers below are "ready" for a head commit
    with no run of its own (pushed with the mark that skips CI: "since then
    only documents changed", "it changes documents only", the same tree).
    Under such a rule GitHub refuses those, and the message `gh` then prints
    offers `--admin`, which is the one thing never to do: it is the rule
    being switched off for one merge.

    Written on 28 November 2026 in the morning, against made-up answers. The
    person set the rule that day: a ruleset on `main`, in force from 11:28
    UTC, which wants `Build & unit tests` and `Documentation shape`. What
    the first minutes under it showed:

    - at 11:34 `gh pr merge 520 --merge --match-head-commit ...` on a head
      with no run was refused: "Pull request #520 is not mergeable: the base
      branch policy prohibits the merge", status 1, and two more lines that
      offer `--auto` and `--admin`. Neither is for an agent: `--admin` is
      the rule switched off for one merge, and `--auto` asks GitHub to
      merge by itself when the two checks have passed, at a time nobody
      chose and on the short run alone (the repository has it switched
      off: `allow_auto_merge` is false);
    - every claim that was open and not in conflict reported BLOCKED from
      the minute the rule was on: no run on its head, since a claim's
      pushes carry the mark. That is `unfinished` here: nothing is said
      then, because the pull request is not finished and the lines above
      this one say so. Asked of #487, a draft under `WIP:` in the middle
      of its work, this said "push a commit without the mark (an empty one
      will do)", which would have been a run for nothing. (BLOCKED says
      nothing of a draft as such: #520, a draft, reported UNSTABLE at
      11:51 with the two checks passed and one job going, and CLEAN when
      all had passed. GitHub merges no draft all the same);
    - `gh pr checks N --required` says "no checks reported" of a head with
      no run: it shows what the rule got only once something has run.
    """
    if unfinished or waits_at_the_gate(state, head_state, required):
        return None
    if state == "BLOCKED":
        names = ", ".join(f"`{name}`" for name in required if name != GATE) or "the checks it names"
        start = (f"GitHub will not merge #{number} as it is (it reports BLOCKED): the rule the person set on `main` "
                 f"wants a passed run of {names} on the head commit {head[:7]}")
        never = " " + NEVER
        if head_state == "none":
            return start + (", and that commit has no run: it was pushed with the mark that skips CI. Push a commit "
                            "without the mark (an empty one will do: `git commit --allow-empty -m \"Start CI on "
                            "the head\"`) and ask again when its run has passed." + never)
        if head_state == "running":
            return start + ", and its run is still going: ask again when it has ended." + never
        if head_state == "failed":
            return start + ", and its run failed (the line above)." + never
        return start + (f", and the run on that commit did not give it that: `gh pr checks {number} --required` shows "
                        "what the rule wants and what it got. Tell the person." + never)
    if state == "BEHIND":
        return (f"GitHub will not merge #{number} as it is (it reports BEHIND): a rule on `main` wants `main` in the "
                f"branch. Merge it (`git fetch origin && git merge origin/main`), push without the mark that skips "
                "CI and let that run pass. And tell the person: with \"Require branches to be up to date before "
                "merging\" on, a landing session cannot land a lot of several pull requests. "
                + NEVER)
    return None


def show_claims() -> int:
    prs = open_pull_requests()
    claims = open_claims(prs)
    main = on_main()
    print(f"main: phases up to {max(main.phases)}, findings up to {max(main.findings)}")
    changed = {pr["number"]: len(pr.get("files") or []) for pr in prs}
    paths_of = {pr["number"]: [entry["path"] for entry in pr.get("files") or []] for pr in prs}
    words = last_words(recent_comments(QUIET_HOURS))
    try:
        at = main_commit()
    except SystemExit:
        at = "origin/main"
    table, archive = main_table(at), main_table(at, ARCHIVE)
    retired = retired_names(main_table(at, RETIRED))
    for claim in claims:
        pushed_at = commit(claim["head"])["commit"]["committer"]["date"]
        pushed = hours_since(pushed_at)
        name = f"  [{claim['agent']}]" if claim.get("agent") else ""
        wrote = words.get(claim.get("agent") or "")
        said = f"; {claim['agent']} wrote {hours_since(wrote[0]):.1f} h ago in #{wrote[1]}" if wrote else ""
        print(f"\n#{claim['number']}{name}  {numbers_of(claim)}  (last commit {pushed:.1f} h ago{said})")
        print(f"    {claim['title'][:110]}")
        own = sorted(name for name in claim["files"] if not claims_nothing(name))
        print("    files: " + (", ".join(own) if own else "(none)"))
        quiet = quiet_note(claim["title"], changed.get(claim["number"], 0), pushed, claim.get("agent"), bool(wrote))
        if quiet:
            # Whether somebody has asked already: one more question of GitHub, of a quiet claim only.
            # And whether it looks whole: one more, of a quiet claim that has the three files.
            asked = asked_already(comments_on(claim["number"]), claim.get("agent"), pushed_at)
            paths = paths_of.get(claim["number"], [])
            whole = looks_whole(claim["number"], paths, "short") and looks_whole(claim["number"], paths, check_runs(claim["head"])[0])
            quiet = quiet_note(claim["title"], changed.get(claim["number"], 0), pushed, claim.get("agent"), bool(wrote), asked, whole)
            print(f"    !! {quiet}")
        for blocking, problem in claim_problems(claim, claims, main, table=table, archive=archive, retired=retired):
            print(f"    {'!!' if blocking else '  '} {problem}")
    for pr in sorted(prs, key=lambda pr: pr["number"]):
        if NOT_A_CLAIM_RE.match(pr["title"]):
            print(f"\n#{pr['number']}  not a claim: {pr['title'][:100]}")
    print(f"\nnumbers: {next_pair()}")
    print(f"checks: {NOT_IN_A_SANDBOX}")
    if retired:
        print(f"retired, on the person's word: {', '.join(name for name, _day in retired.values())} (`{RETIRED}`). "
              "None of these names is free, and a pull request under one is nobody's to take or to merge")
    broken = main_run_note()
    if broken:
        print(f"\n!! {broken}")
    mine = own_pull_request(prs, git("rev-parse", "--abbrev-ref", "HEAD").stdout.strip())
    if mine:
        board = board_number(prs)
        for line in written_to_you(mine, board, board_comments(board, back_to=mine.get("createdAt") or ""),
                                   comments_on(mine["number"])):
            print(f"\n{line}")
    return 0


def own_pull_request(prs: list[dict], branch: str) -> dict | None:
    """The open pull request of the branch this checkout is on, when it is
    somebody's work: not the board, and not a landing session's own."""
    if not branch or branch == "HEAD":
        return None
    return next((pr for pr in prs if pr.get("headRefName") == branch and not NOT_A_CLAIM_RE.match(pr["title"])), None)


def written_to_you(pr: dict, board: int | None, comments: list[dict] | None, in_it: list[dict]) -> list[str]:
    """The last lines of `check_pr.py` with no argument, for the agent whose
    branch this is: that its pull request was sent back at the head it has,
    and what else was written about it since the agent's last word there.

    Every turn begins with that command (AGENTS.md, "The turn"). Until
    11 December 2026 it said what `main` holds and nothing of what had been
    written to the one who asked: an agent whose pull request went back
    after its turn had ended was woken by the person, and the person had to
    tell it, each time, to go and read what the landing session had written
    ("right now I'm still telling an AI agent to check what lander has told
    it"). Now any word of the person's will do."""
    number = pr["number"]
    lines: list[str] = []
    back = sent_back(comments or [], number)
    if back and pr.get("headRefOid", "").startswith(back[0]):
        lines.append(f"!! #{number}, your pull request, is yours again. The landing session wrote:\n\n{back[1]}\n\n"
                     f"Read the note above that line in #{number} first (`gh pr view {number} --comments`): the cases, "
                     "what a mend wants asked, the page. Change it, push, make it ready again if that line made it a draft "
                     f"(`gh pr ready {number}`), let CI pass on the new head commit, and then: "
                     f"python3 tools/ci/check_pr.py merge {number}")
    notes = notes_about(number, in_it, comments or [], claim_of(pr).get("agent"))
    if notes:
        lines.append(f"!! written about #{number}, your pull request, since your last word there, in #{number} or on the board"
                     + (f" (#{board})" if board is not None else "") + ":\n\n"
                     + "\n".join(f"  {line}" for line in notes)
                     + f"\n\nRead it whole where it stands (`gh pr view {number} --comments`), do what it asks of you, and "
                     f"answer in #{number} in one line, your name first: these lines stay until you have.")
    return lines


def staleness(head: str, main_sha: str) -> tuple[int, str]:
    """(how many commits of `main` the head does not have, why it cannot merge, or "").

    A pull request opened from a `main` that has since moved is not wrong by
    itself -- most are, and merging it is the point. What went wrong once is a
    "Land #N" opened from a base 39 commits old that no longer merged at all:
    it read as a correct claim from every angle this file looked at, because
    `claim N` only ever asked about numbers and file overlap. GitHub was the
    first thing to say CONFLICTING, and by then the session had spent the work.

    So `claim N` now asks the one question that would have caught it: would
    this merge? `git merge-tree` answers the way GitHub does, in the clone,
    with no checkout and no branch moved.
    """
    behind = 0
    counted = git("rev-list", "--count", f"{head}..{main_sha}")
    if counted.returncode != 0:
        # The clone does not have one of the two commits, so git counted
        # nothing. Until 25 November 2026 that was read as nought: asked
        # about #415 from a clone that had not fetched its head, `claim 415`
        # said "main is in the head commit" of a pull request that was 45
        # commits behind `main` and in conflict with it.
        return -1, (f"this clone does not have the commit {head[:7]}, so nobody can say here whether it merges "
                    f"with main: fetch it (`git fetch origin refs/pull/N/head`) and ask again")
    try:
        behind = int(counted.stdout.strip() or "0")
    except ValueError:
        behind = 0
    if behind == 0:
        return 0, ""
    for _ in range(4):      # a sandbox's clone is shallow: go back until the two share an ancestor
        if git("merge-base", main_sha, head).returncode == 0:
            break
        if git("rev-parse", "--is-shallow-repository").stdout.strip() != "true":
            break
        git("fetch", "--quiet", "--deepen=500", "origin", "main")
    merged = git("merge-tree", "--write-tree", main_sha, head)
    if merged.returncode == 1:
        conflicting = sorted({line.split("\t")[-1] for line in merged.stdout.split("\n") if "\t" in line})
        named = ", ".join(conflicting[:4]) + (" and more" if len(conflicting) > 4 else "")
        return behind, (f"it does not merge with main any more ({named})" if named
                        else "it does not merge with main any more")
    return behind, ""


def staleness_problems(claim: dict, main_sha: str) -> list[tuple[bool, str]]:
    """Whether the branch still merges into `main`: (blocking, what).

    Kept apart from `claim_problems`, which is about numbers and files and is
    tested on claims that have no head and no `main`: this one asks git.
    """
    if not claim.get("head"):
        return []
    if claim.get("number") and git("cat-file", "-e", claim["head"] + "^{commit}").returncode != 0:
        fetched(f"refs/pull/{claim['number']}/head")     # another agent's pull request: its head is not here yet
    behind, why = staleness(claim["head"], main_sha)
    if behind < 0:
        return [(True, why)]
    if behind == 0:
        return [(False, f"main is in the head commit {claim['head'][:7]}")]
    if why:
        return [(True, f"{why}: it is {behind} commit(s) behind main. Merge main in, "
                       f"or close it if what it was for has landed")]
    return [(False, f"{behind} commit(s) behind main, and it still merges")]


# A row whose title is struck through and whose work landed under another
# number. The rules let a pull request strike such a row when it takes no phase
# and no finding of its own ("The files every pull request changes", point 4),
# and this is what keeps that from being a licence to rewrite any row: take the
# strike marks off, take the **Done in Phases N** and the links it brought away,
# and the row has to be `main`'s, word for word. Every phase it names has to be
# one `main` has a write-up for.
#
# #1562, 28 December 2026: eleven rows of the table were finished and could not
# be struck. Two of them — 118 and 121 — have said in their own files since 10
# and 11 December that "the strike waits for room"; `AGENTS.md` has room, and
# the rows still cannot be struck, because a later pull request may not change a
# row which does not name its own number.
DONE_IN = re.compile(r"\s*\*\*Done in Phases? (?P<phases>[0-9][0-9, ]*(?:and [0-9]+)?)\*\*")


def struck_only(before: str, after: str) -> tuple[bool, list[int]]:
    """(whether the only change to the row is its strike, the phases it names).

    `before` is the row on `main`, `after` the row here. The shape the rules
    ask for is
    `| ~~**The title**~~ **Done in Phase N** ([phase](...)) ([task](...)) |`;
    a strike that also changes a word of the row is not a strike, and the row
    is somebody else's to change.
    """
    first = after.find("~~")
    second = after.find("~~", first + 2) if first >= 0 else -1
    if first < 0 or second < 0:
        return False, []
    unwrapped = after[:first] + after[first + 2:second] + after[second + 2:]
    done = DONE_IN.search(unwrapped)
    if not done:
        return False, []
    phases = [int(number) for number in re.findall(r"\d+", done.group("phases"))]
    head, tail = unwrapped[:done.start()], unwrapped[done.end():]
    if head + tail == before:
        return True, phases         # a strike and nothing else
    if not tail.startswith(" ("):
        return False, []
    depth, opened = 0, False
    for index, character in enumerate(tail):
        if character == "(":
            depth, opened = depth + 1, True
        elif character == ")":
            depth -= 1
            if opened and depth == 0:
                group, rest = tail[:index + 1], tail[index + 1:]
                break
    else:
        return False, []
    targets = re.findall(r"\]\(([^)]+)\)", group)
    numbers = [int(number) for target in targets
               for number in re.findall(r"docs/(?:phases|findings)/(\d+)-", target)]
    allowed = all(target.startswith(("docs/phases/", "docs/findings/", "docs/tasks/")) for target in targets)
    if not allowed or not set(numbers) <= set(phases):
        return False, []            # a link to a write-up the strike does not name
    return head + rest == before, phases


def landed_phases(sha: str) -> set[int]:
    """The phases `main` at `sha` has a write-up for: a strike may name these
    and no other, so no row is struck for work that is not in the tree."""
    listed = git("ls-tree", "-r", "--name-only", sha, "docs/phases")
    if listed.returncode != 0:
        return set()
    return {int(found.group(1)) for name in listed.stdout.split("\n")
            if (found := re.match(r"docs/phases/(\d+)-", name))}

def rows_of_others(base_text: str, head_text: str, number: int,
                    landed: set[int] | None = None) -> list[str]:
    """The rows of "Open tasks" that a pull request changes and that are not
    its own: for each, what to tell its agent, with the place where the row
    differs. `base_text` is AGENTS.md where the branch left `main`, and
    `head_text` the one of its head.

    A pull request changes its own row and takes nothing out (AGENTS.md,
    "Working together"), and until 30 November 2026 nothing looked inside a
    row: check_docs.py counts the rows and the lines outside the table. #609
    had named its three files by 608, was told to rename them, and changed
    every `608` of AGENTS.md to `609`: the row of Phase 566 then said that
    test262 had gone from 607 to 609 of 634 where it had said 608, and the
    row of Phase 576 that it had started from 609. Both tools said ok. The
    landing session saw it in the diff, which it reads and no tool does.

    A row is the pull request's own when it names its number after the
    change: `Phase N` (or `Phases M and N`), `finding N`, `#N`, or a file
    `N-...` of docs/phases/ or docs/findings/. A row struck for a phase that
    is not the change's own is not its own either, unless the strike is the
    only change to the row and every phase it names is one `main` has a
    write-up for (`struck_only`): the rule that lets a document-only pull
    request strike a row whose work landed under another number (#1562, and
    rows 118 and 121, held open by `AGENTS.md`'s budget since 10 December). So a row that an agent updates
    for its task passes as soon as it carries the link to what was written,
    which the rules ask for anyway; the bare number does not do, since
    `609/634` was the fault. A row is known by its title in bold; one whose
    title is gone or new is not this check's (the count of rows is
    check_docs.py's).

    Tried on the 124 pull requests merged before it was written: #590 had done
    the same on 30 November (`y 498/539/589` became `590` in the row of the
    geometry a script reads, and went onto `main` that way); two had changed
    a row without naming their phase in it (#475, #548); two were the landing
    session's own, which carry the rows of their lots and are not asked
    (#516, #550); the other 119 passed.
    """
    import check_rows

    def rows(text: str) -> dict[tuple[str, int], str]:
        """The rows by title, and by which of that title it is: two rows
        had one title on 30 November 2026, and the second was not looked at."""
        lines, _ = check_rows.mended(text.split("\n"))
        span = check_rows.table_span(lines)
        found: dict[tuple[str, int], str] = {}
        seen: dict[str, int] = {}
        for line in (lines[span[0]:span[1]] if span else []):
            title = check_rows.title_of(line)
            if title and not check_rows.is_empty_row(line):
                seen[title] = seen.get(title, 0) + 1
                found[(title, seen[title])] = line
        return found

    own = own_words(number)
    head = rows(head_text)
    problems = []
    for (title, which), before in rows(base_text).items():
        after = head.get((title, which))
        if after is None or after == before or own.search(after):
            continue
        struck, phases = struck_only(before, after)
        if struck and phases and (landed is None or all(phase in landed for phase in phases)):
            continue     # struck for a phase `main` has, and nothing else changed
        first = next((i for i, (a, b) in enumerate(zip(before, after)) if a != b), min(len(before), len(after)))
        last = next((i for i, (a, b) in enumerate(zip(reversed(before), reversed(after))) if a != b),
                    min(len(before), len(after)))
        last = min(last, len(before) - first, len(after) - first)
        start = max(0, first - 30)
        was, now = before[start:len(before) - last + 12], after[start:len(after) - last + 12]
        problems.append(f"the row \"{title[:60]}\" of \"Open tasks\" is changed and does not name Phase {number}: where "
                        f"main has \"…{was[:90]}…\" it has \"…{now[:90]}…\". A pull request changes its own row: if this is "
                        f"another task's, put it back (a number replaced through the whole file does this); if it is this "
                        f"task's, name Phase {number} in it with the link to what was written "
                        "(`git diff origin/main... -- AGENTS.md` shows every row it changes)")
    return problems


def others_rows(number: int, head: str, main_sha: str) -> list[str]:
    """`rows_of_others` for a pull request's head, asked of git: nothing when
    either AGENTS.md cannot be read (the head is fetched by the callers)."""
    if not head or not main_sha:
        return []
    fork = git("merge-base", head, main_sha).stdout.strip()
    before = git("show", f"{fork}:AGENTS.md") if fork else None
    after = git("show", f"{head}:AGENTS.md")
    if before is None or before.returncode != 0 or after.returncode != 0:
        return []
    added = git("diff", "--name-only", "--diff-filter=A", fork, head, "--", *NUMBERED_DIRECTORIES)
    return (rows_of_others(before.stdout, after.stdout, number, landed_phases(main_sha))
            + files_of_others(number, fork, head)
            + unnumbered(number, added.stdout.splitlines() if added.returncode == 0 else []))


# Where every pull request adds files of its own, each called by its number.
NUMBERED_DIRECTORIES = ("docs/phases", "docs/findings", "tests/suites", "docs/tasks")


def unnumbered(number: int, added: list[str]) -> list[str]:
    """The files a pull request adds in those directories that are not called
    by its own number: by no number at all, or by another one.

    The landing session takes no pull request that adds such a file
    (`takeable`, tools/watch/watch.sh: #393, 25 November 2026; docs/tasks/
    since 30 November). On 3 December 2026 #673 added
    `docs/tasks/form-submission.md`. `merge 673` said nothing of it, the
    agent finished, and heard it from the landing session three minutes
    later, as the second thing it was sent back for. What the landing
    session refuses, `claim N` and `merge N` say first.

    Another number, since the evening of that day. #694 added
    `tests/suites/688-fetch-network-error-is-a-type-error.cpp`: its task's
    file, which #688 had written, gave the suite that name. `claim_problems`
    asks about a numbered file of the `Files:` line, and passes one whose
    number `main` has a phase for, as a write-up or a suite of `main` that
    is changed here: it does not ask whether `main` has the file. So
    nothing here said NO to it. The agent finished at 17:41 and was sent
    back for the name at 17:45; at 19:20 it pushed again, with what its
    failed run had named mended and the name as it was, and of that head
    `merge 694` said NO to nothing. It renamed the file at 19:30."""
    problems = []
    for name in added:
        directory = next((d for d in NUMBERED_DIRECTORIES if name.startswith(d + "/")), None)
        if directory is None:
            continue
        rest = name[len(directory) + 1:]
        other = re.match(r"(\d+)-(.*)", rest)
        if other and int(other.group(1)) == number:
            continue
        if other:
            problems.append(f"`{name}` is added and is called by {other.group(1)}, which is not this pull request's number: "
                            f"a file added there is `{directory}/{number}-...`, and the landing session takes no pull "
                            f"request that adds another (`git mv {name} {directory}/{number}-{other.group(2)}`, and the "
                            f"same wherever the name or that number is written for this file: its first line, the "
                            f"`Files:` line of the pull request)")
            continue
        move = f" (`git mv {name} {directory}/{number}-{rest}`, and the same name wherever it is written)" if "/" not in rest else ""
        problems.append(f"`{name}` is added and is not called by this pull request's number: a file added there is "
                        f"`{directory}/{number}-a-few-words{os.path.splitext(rest)[1]}`, and the landing session takes "
                        f"no pull request that adds another{move}")
    return problems


def task_left_as_it_was(task: str | None, table: list[str], changed: list[str] | None) -> list[str]:
    """The rows of "Open tasks" that a `Task:` line names, when the pull
    request changes neither AGENTS.md nor any file of docs/tasks/: it lands,
    and `main` goes on saying of its task what it said before.

    "The pull request rewrites its task to what is left" (AGENTS.md, "What
    done means"), and nothing asked whether it had. Of the last 160 pull
    requests merged before 4 December 2026, 143 are not a watch's own; 72 of
    those name a row in their `Task:` line, and three of the 72 changed no
    row and no file of docs/tasks/:

    - #702 (3 December): TLS to an `https://` proxy landed, and the task's
      file went on saying twice that it "remains out of scope";
    - #628 (3 December): the terminal took the full UAX #29 classes, and its
      task's file still lists them under "Still open";
    - #565 (3 December, merged between two watches): four files of an AV1
      decoder, and a row that says "there is no AV1 decoder".

    Each time the landing session wrote the paragraph, or nobody did. On
    4 December #725 came finished the same way: it makes the network fuzzer
    a make target, which is all its row asks for, and the row "The network
    fuzzer is not yet a make target or a sanitizer-run part" was left as it
    was, with its file. `merge 725` said NO to nothing.

    What is asked is little, so that it is never asked wrongly: any change
    to AGENTS.md or to a file of docs/tasks/ answers it, since a pull request
    may write what is left into a row of its own, or a file of its own, and
    name the row it came from. A line that names no row is not asked
    (`check_rows.rows_named`: the row's title stands in the line, or, since
    #738 on 4 December, the path or the heading of the row's file), nor is a
    row that is struck through on `main` already. Asked by `merge N` and not
    by `claim N`: a claim has done nothing yet.

    `changed` is None when GitHub lists more files than it shows: then
    nothing is known, and nothing said."""
    if not task or not table or changed is None:
        return []
    if any(name == "AGENTS.md" or name.startswith("docs/tasks/") for name in changed):
        return []
    import check_rows
    problems = []
    for at in sorted(check_rows.rows_named([task], table, check_rows.heading_of)):
        row = table[at]
        if check_rows.is_done_row(row):
            continue
        path = check_rows.task_file(row)
        where = (f"`{path}`: what this pull request did, with the link to its write-up, and what is still open" if path
                 else "its row of the table, which still has its text: what is left of it")
        problems.append(f"its `Task:` line names the row **{check_rows.title_of(row)}**, and it changes neither AGENTS.md "
                        "nor a file of docs/tasks/: when it lands, `main` goes on saying of this task what it said "
                        f"before. A pull request rewrites its task to what is left, in {where}. When nothing is left, "
                        "strike the row's title through and say where it was done (AGENTS.md, \"The files every pull "
                        "request changes\", point 5)")
    return problems


def write_up_missing(number: int, phase: int | None, finding: int | None, changed: list[str] | None) -> list[str]:
    """What is said of a pull request whose third line names a phase and a
    finding, and which has no file for one of them: `docs/phases/P-...md`,
    `docs/findings/F-...md`.

    "The write-up: your phase's file and your finding's file say what was
    wrong, what changed, how it was verified, and what is still open"
    (AGENTS.md, "What done means"), and nothing asked whether the files were
    there. Of the 160 newest merged pull requests on 4 December 2026 (#566
    to #736), 143 are not a watch's own, and 138 of those name a phase or a
    finding. Three of the 138 landed without a file that their third line
    names: #702 (the WebSocket frames) has neither, and #602 and #696 have a
    phase and no finding. #565, older than those 160 and merged between two
    watches on 3 December (four files of an AV1 decoder), has neither. For
    #702 and #565 a paragraph in the task's file is all that `main` says of
    the work, and the landing session wrote it.

    On 4 December #737 came finished the same way: "Phase and finding: this
    pull request's number", a paragraph in its task's file that says "Phase
    737" where the phases beside it have their two links, and neither file.
    `merge 737` said NO to nothing. The landing session sent it back by hand,
    two minutes after it was finished.

    It cannot be mended afterwards: a file `737-...` is added by #737 and by
    no other pull request (`unnumbered`, above). So `merge N` says it, before
    the pull request is anybody's to land. A change that is no phase says so
    in its third line (`No phase, no finding: why`), and is not asked.

    `changed` is None when GitHub lists more files than it shows: then
    nothing is known, and nothing said."""
    if changed is None:
        return []
    lacking = [(kind, mine, folder) for kind, mine, folder in (("Phase", phase, "docs/phases"), ("finding", finding, "docs/findings"))
               if mine is not None and not any(name.startswith(f"{folder}/{mine}-") for name in changed)]
    if not lacking:
        return []
    says = " and ".join(f"{kind} {mine}" for kind, mine, _folder in lacking)
    files = " nor ".join(f"`{folder}/{mine}-a-few-words.md`" for _kind, mine, folder in lacking) if len(lacking) > 1 \
        else f"`{lacking[0][2]}/{lacking[0][1]}-a-few-words.md`"
    return [f"its third line says {says}, and it has {'neither ' if len(lacking) > 1 else 'no '}{files}: the write-up is a part "
            "of done (AGENTS.md, \"What done means\": what was wrong, what changed, how it was verified, with a command anyone "
            "can run and the number it prints, and what is still open), and it cannot come afterwards, since a file under "
            f"this number is added by #{number} alone. A change that is no phase says so in its third line "
            "(`No phase, no finding: why`)"]


def not_said_twice(said: list[str], problems: list[str]) -> list[str]:
    """`problems` (of `others_rows`) without what `said` (of `claim_problems`)
    has said of the same file: `claim N` asks both, and a file of the
    `Files:` line that is added under a number `main` does not have is known
    to both."""
    called = {found.group(1) for line in said
              if (found := re.match(r"`([^`]+)` is called by \d+, and this pull request's number is ", line))}
    return [problem for problem in problems
            if not ((found := re.match(r"`([^`]+)` is added and is called by ", problem)) and found.group(1) in called)]


def own_words(number: int) -> re.Pattern[str]:
    """What a text says when it names pull request `number`: its phase, its
    finding, `#N`, or a write-up `N-...` of docs/phases/ or docs/findings/."""
    return re.compile(rf"(?:[Pp]hases?|[Ff]indings?)\s+(?:\d+(?:\s*,\s*|\s+and\s+|\s*/\s*))*{number}\b"
                      rf"|#{number}\b|docs/(?:phases|findings)/{number}-")


def files_of_others(number: int, fork: str, head: str) -> list[str]:
    """The files of docs/tasks/ that a pull request changes and that are not
    its own task's: `rows_of_others` for the text of a row, which is a file
    since 30 November 2026. A file it changes names its phase after the
    change, as a row did; one it takes away is said, whatever it names."""
    listing = git("diff", "--name-status", "--no-renames", fork, head, "--", "docs/tasks")
    if listing.returncode != 0:
        return []
    own, problems = own_words(number), []
    for line in listing.stdout.splitlines():
        status, _tab, name = line.partition("\t")
        if status == "D":
            problems.append(f"`{name}` is taken away: the file of a task stays, done or not (the row of a finished task is "
                            f"struck through, and the landing session moves the row)")
        elif status == "M" and not own.search(git("show", f"{head}:{name}").stdout):
            problems.append(f"`{name}` is changed and does not name Phase {number}: a pull request changes the file of its "
                            f"own task. If this is another task's, put it back (`git checkout origin/main -- {name}`; a "
                            f"number replaced through every file does this); if it is this task's, write in it what "
                            f"Phase {number} did, with the link to its write-up")
    return problems


def check_claim(number: int) -> int:
    prs = open_pull_requests()
    claims = open_claims(prs)
    mine = next((c for c in claims if c["number"] == number), None)
    if mine is None:
        if any(pr["number"] == number for pr in prs):
            print(f"ok  #{number} is the board or a watch: it claims no task, no numbers and no files")
            return 0
        sys.exit(f"#{number} is not an open pull request")
    main = on_main()
    report = Report()
    for line in written_note(number, mine.get("agent")):
        print(line)
    at = main_commit()
    said = []
    for blocking, problem in claim_problems(mine, claims, main, table=main_table(at), archive=main_table(at, ARCHIVE),
                                            retired=retired_names(main_table(at, RETIRED))):
        (report.no if blocking else report.note)(problem)
        said.append(problem)
    for blocking, problem in staleness_problems(mine, at):
        (report.no if blocking else report.ok)(problem)
    for problem in not_said_twice(said, others_rows(number, mine.get("head") or "", at)):
        report.no(problem)
    its = next(pr for pr in prs if pr["number"] == number)
    not_a_draft = draft_note(number, its["title"], bool(its.get("isDraft")))
    for kind, text in claim_end(number, numbers_of(mine), report.failed, not_a_draft, next_pair):
        getattr(report, kind)(text)
    report.note(NOT_IN_A_SANDBOX)
    broken = main_run_note()
    if broken:
        report.note(f"!! {broken}")
    return 1 if report.failed else 0


def state_of(latest: list[tuple[str, str, str]]) -> tuple[str, list[str]]:
    """'passed', 'short', 'failed', 'running' or 'none' for the jobs of a commit,
    each (name, status, conclusion) in lower case, and the ones that are not green.

    'short' is the run every push to a pull request gets
    (.github/workflows/ci.yml): the build, the unit suites, the documents
    and the corpora passed, and every other job was skipped, because the
    whole of CI runs on the lot the pull request lands in, or when `merge
    N` asks for it. It is enough to be taken into a lot. It is not enough
    for anybody to merge on.
    """
    if not latest:
        return "none", []
    bad = [f"{name}: {conclusion or status}" for name, status, conclusion in latest
           if conclusion not in ("success", "skipped", "neutral")]
    if not bad:
        return ("short" if any(conclusion == "skipped" for _n, _s, conclusion in latest) else "passed"), []
    if any(status != "completed" for _n, status, _c in latest):
        return "running", bad
    return "failed", bad


def check_runs(sha: str) -> tuple[str, list[str]]:
    """`state_of` for a commit."""
    runs = gh_json("api", f"{REPO}/commits/{sha}/check-runs?per_page=100").get("check_runs", [])
    # A job that was run again leaves both attempts: the last one of a name counts.
    # The last is the one of the later run (a check run names its suite, and a
    # later run has the higher suite), and within a run the one that began
    # later. By the hour alone a `skipped` record that a cancelled run writes
    # while it is torn down can come after a job of the run that cancelled it
    # (#941, 8 December 2026: tools/watch/watch.sh, RUNS_JQ, has what it cost).
    latest: dict[str, dict] = {}
    for entry in sorted(runs, key=lambda r: ((r.get("check_suite") or {}).get("id") or 0, r.get("started_at") or "")):
        latest[entry["name"]] = entry
    return state_of([(r["name"], (r["status"] or "").lower(), (r["conclusion"] or "").lower()) for r in latest.values()])


def short_run_note(head: str, number: int | None = None) -> str:
    """What to say of a short run to somebody who is about to merge on it."""
    return (f"only the short run of CI passed on {head[:7]} (build, unit suites, documents, the corpora): that is "
            "what every push to a pull request gets, and the sanitizer jobs and the deep pages were skipped. "
            "Nobody merges on that"
            + ("" if number is None else
               f". The label is off now, which starts every job on {head[:7]}: ask again when they have ended"))


def delta(base: str, tip: str) -> tuple[int, list[str] | None]:
    """How many commits `tip` has that `base` has not, and the files they
    change. None for the files when GitHub lists so many that some may be
    missing: a caller that cannot see every file must not call them harmless.
    """
    comparison = gh_json("api", f"{REPO}/compare/{base}...{tip}")
    files = comparison.get("files") or []
    names = sorted({name for entry in files
                    for name in (entry["filename"], entry.get("previous_filename")) if name})
    return comparison["ahead_by"], (None if len(files) >= 300 else names)


def all_of(kind: re.Pattern[str], files: list[str] | None) -> bool:
    """Every file is of this kind. Not knowing the files is not knowing that."""
    return files is not None and all(kind.search(name) for name in files)


def some(files: list[str] | None, limit: int = 6) -> str:
    if files is None:
        return "more files than GitHub lists"
    if not files:
        return "nothing"
    return ", ".join(files[:limit]) + (f" and {len(files) - limit} more" if len(files) > limit else "")


UNMARKED_END = "Push a commit without the mark (an empty one will do), and ask again"


class Evidence(NamedTuple):
    """What `merge N` found out about CI and `main`, before it decides."""
    head: str
    behind: int                     # commits of main that are not in the head
    main_files: list[str] | None    # the files those commits change
    pr_files: list[str] | None      # the files the pull request changes
    head_state: str                 # CI on the head: passed, failed, running, none
    head_bad: list[str]             # ...and the jobs that are not green
    ran_on: str | None              # the nearest commit of the branch with a CI run: the head, or one before it
    ran_state: str                  # ...and what that run says
    since: list[str] | None         # the files changed from that commit to the head
    same_tree: bool = False         # merged with main, the tree is the tree of `ran_on`, file for file
    merged_alone: bool = False      # no run on the head, which is `ran_on` with main merged in by git alone, documents apart


def ci_verdict(e: Evidence, watch_on: bool = False) -> tuple[list[tuple[bool, str]], bool]:
    """(the lines to report, whether the quick checks decide the rest).

    One rule, in three places: a step of CI says again what it said when
    nothing it reads has changed. So a new run is needed only when both sides
    of the merge changed something other than documents and the checks that
    read them. The quick checks are then run on the tree that would be merged,
    because that tree is not the one CI saw.
    """
    head = e.head[:7]
    lines: list[tuple[bool, str]] = []
    quick = False
    # What to do about a head that is a green commit with main merged in and
    # has no run, when no watch is on and somebody is to merge on it.
    unmarked = "" if not (e.merged_alone and e.ran_on) else (
        f". {head} is {e.ran_on[:7]} with main merged in by git alone, documents apart, and no run started on it: "
        "its message carries the mark that skips CI, or it was in conflict with main when it was pushed. "
        + UNMARKED_END)
    documents_only = all_of(DOCUMENT, e.pr_files)
    quick_only = all_of(QUICK, e.pr_files)

    # The same tree. The rule at its plainest: the merge would put on main the
    # very tree a run passed on, so no step has anything new to read. It is
    # what a pull request that carries other pull requests' heads meets when
    # one of them is merged by its own agent first (main has moved, by commits
    # the branch had already), and what a head meets that is a merge which
    # changed no file. One line answers both questions below.
    if e.same_tree and e.ran_on is not None and e.ran_state == "passed" and e.head_state != "failed":
        lines.append((True, f"CI passed on {e.ran_on[:7]}, and merged with main this is the tree of that commit, "
                            "file for file: whatever main has since, the branch had already. No new CI run for that"))
        return lines, True

    # main
    if e.behind == 0:
        lines.append((True, f"main is in the head commit {head}"))
    elif all_of(QUICK, e.main_files):
        quick = True
        lines.append((True, f"main has moved by {e.behind} commit(s) that change only documents and the checks "
                            f"that read them ({some(e.main_files)}): no new CI run for that"))
    elif quick_only:
        quick = True
        lines.append((True, f"main has moved by {e.behind} commit(s), and this pull request changes only documents "
                            f"and the checks that read them ({some(e.pr_files)}): no new CI run for that"))
    elif watch_on:
        # A `main` that has moved is the landing session's to deal with: it
        # tests the pull request merged with `main` as it then is, with
        # whatever else is finished, in one run. An agent that merges `main`
        # itself starts a run of its own and moves the head under that. (Until
        # 10 December 2026 this was so only while a watch was on: `watch_on`
        # is now true whenever an agent asks, see `check_merge`.)
        lines.append((True, f"main has moved by {e.behind} commit(s) that are not in {head}: that is the landing "
                            "session's to deal with, watch or no watch. Do not merge main into the branch"))
    else:
        lines.append((False, f"main has moved: {e.behind} of its commits are not in {head}, and they change "
                             f"{some([f for f in e.main_files if not QUICK.search(f)] if e.main_files is not None else None)}. "
                             "Merge it, build, run the checks, push, and let CI pass on that commit"))

    # CI
    if e.head_state == "failed":
        lines.append((False, f"CI on {head}: " + "; ".join(e.head_bad)))
    elif documents_only:
        quick = True
        lines.append((True, f"it changes documents only ({some(e.pr_files)}): the whole of CI need not run on it"))
    elif e.head_state == "passed":
        lines.append((True, f"CI passed on the head commit {head}"))
    elif e.head_state == "short":
        if watch_on:
            lines.append((True, f"the short run of CI passed on the head commit {head} (build, unit suites, documents, "
                                "the corpora); the whole of CI runs on the lot it lands in"))
        else:
            lines.append((False, short_run_note(e.head)))
    elif e.head_state == "running":
        lines.append((False, f"CI on {head}: " + "; ".join(e.head_bad)))
    elif e.ran_on is None:
        lines.append((False, f"no CI run on {head} or on the 30 commits before it"))
    elif e.ran_state == "short" and not watch_on:
        lines.append((False, f"no CI run on {head}, and " + short_run_note(e.ran_on) + unmarked))
    elif e.ran_state not in ("passed", "short"):
        lines.append((False, f"no CI run on {head}; the last one, on {e.ran_on[:7]}, {e.ran_state}"))
    elif all_of(DOCUMENT, e.since):
        quick = True
        lines.append((True, f"CI passed on {e.ran_on[:7]}, and since then only documents changed "
                            f"({some(e.since)}). Say so in the pull request"))
    elif quick_only and e.since is not None and not set(e.since) & {f for f in e.pr_files if not DOCUMENT.search(f)}:
        # `main` was merged into the branch since the run, which brought in
        # whatever `main` had. What had to pass on a runner is this pull
        # request's own copy of the checks, and that is as it was then.
        quick = True
        own = [f for f in e.pr_files if not DOCUMENT.search(f)]
        lines.append((True, f"CI passed on {e.ran_on[:7]}; since then main was merged in, and the checks this pull "
                            f"request changes ({some(own)}) are as they were. Say so in the pull request"))
    elif e.merged_alone and watch_on:
        # AGENTS.md, "Working together", point 3: a pull request that went
        # back for a conflict in documents comes back as `main` merged into
        # the head that was green, under the mark that skips CI, and is taken
        # with no run of its own. The landing session's tool has taken such
        # heads since 24 November (tools/watch/watch.sh, `code_was_green`);
        # until 28 November this one said "not ready" of them.
        lines.append((True, f"CI passed on {e.ran_on[:7]}, and {head} is that commit with main merged in by git alone, "
                            "documents apart: it needs no run of its own. The landing session "
                            "takes it as it is, and every job of CI runs on the lot it lands in"))
    else:
        code = None if e.since is None else [f for f in e.since if not DOCUMENT.search(f)]
        lines.append((False, f"no CI run on {head}; since the last one, on {e.ran_on[:7]}, these changed: {some(code)}"
                             + unmarked))

    return lines, quick and all(ok for ok, _text in lines)


def fetched(ref: str) -> str | None:
    """A ref of GitHub's, fetched into the clone: its commit, or None."""
    done = subprocess.run(("git", "fetch", "--quiet", "origin", ref), cwd=ROOT, capture_output=True, text=True)
    if done.returncode != 0:
        return None
    found = subprocess.run(("git", "rev-parse", "FETCH_HEAD"), cwd=ROOT, capture_output=True, text=True)
    return found.stdout.strip() or None


def git(*arguments: str) -> subprocess.CompletedProcess[str]:
    identity = {"GIT_AUTHOR_NAME": "check_pr", "GIT_AUTHOR_EMAIL": "check_pr@localhost",
                "GIT_COMMITTER_NAME": "check_pr", "GIT_COMMITTER_EMAIL": "check_pr@localhost"}
    return subprocess.run(("git", *arguments), cwd=ROOT, capture_output=True, text=True,
                          env={**os.environ, **identity})


# The job of CI that runs the checks which read documents (QUICK_CHECKS).
DOCUMENTS_JOB = "Documentation shape"


def job_passed(sha: str, name: str) -> bool:
    """Whether the newest job of that name on a commit has ended and passed."""
    runs = gh_json("api", f"{REPO}/commits/{sha}/check-runs?per_page=100").get("check_runs", [])
    newest = max((run for run in runs if run.get("name") == name), key=lambda run: run.get("started_at") or "", default=None)
    return newest is not None and (newest.get("conclusion") or "").lower() == "success"


def asks_early(head_state: str, landing: bool = False, documents_passed: bool = False) -> bool:
    """Whether `merge N` runs the checks that read documents itself, before
    CI has: when no run on the head has ended yet (it is going, or none has
    begun), and it is not the landing session that asks, which reads CI.
    Not when the run that is going has passed those checks already
    (`documents_passed`): on 3 December 2026 `merge 659`, asked at 02:08
    UTC while the last job of its run was going, ran them once more, a
    quarter of a minute, and said what CI's "Documentation shape" "will
    find". That job had passed on that head at 01:54 and again at 01:59.

    On 1 December 2026 #653 was finished at 21:27 UTC: pushed, `WIP:` off,
    made ready, in half a minute. Its suite's file had six `TEST(` and four
    `#include` lines, which tests/suites/README.md forbids and `make test`
    does not mind. CI's "Documentation shape" said so at 21:32. No watch
    was on, nothing came from its agent after that, neither a push nor a
    comment, and the pull request stood finished and red for 25 hours,
    until the next watch read it.
    `merge 653`, asked at 21:28, would have said "CI on 1510441: running",
    which was true. It runs these checks now, on the tree the merge would
    make, and says what they say while its agent is there to hear it."""
    return head_state in ("running", "none") and not landing and not documents_passed


def early_lines(failures: list[str], called: str) -> list[tuple[str, str]]:
    """What `merge N` says of the checks it ran before CI had (`asks_early`):
    (`no`, `ok` or `note`, the line). A tree that could not be checked out
    here is a remark and no refusal: CI will run them."""
    if failures and all(failure.startswith("could not check out") for failure in failures):
        return [("note", f"the checks that read documents were not run here ({failures[0]}): CI's `Documentation shape` runs them")]
    if failures:
        return [("no", f"on {called}: {failure}") for failure in failures] + [
            ("note", "CI's `Documentation shape` runs the same checks and will say the same: mend it now, and push")]
    return [("ok", f"on {called}, the checks that read documents pass, as CI's `Documentation shape` will find: "
                   + ", ".join(name for name, _arguments in QUICK_CHECKS))]


def tree_to_merge(number: int, head: str, main_sha: str, behind: int) -> tuple[str | None, str, str]:
    """(a commit with the tree `gh pr merge` would put on main, what to call it, why there is none).

    When `main` is in the head that is the head. Otherwise the two are merged
    here, with `git merge-tree`, which is what GitHub merges with; nothing is
    checked out and no branch moves. GitHub's own `refs/pull/N/merge` is not
    used: twenty minutes after `main` had moved it was still the merge with
    the `main` of before.
    """
    if fetched(f"refs/pull/{number}/head") != head:
        return None, "", f"could not fetch the head commit {head[:7]} to run the checks on"
    if behind == 0:
        return head, f"the head commit {head[:7]}", ""
    for _ in range(4):      # a sandbox's clone is shallow: go back until the two have an ancestor in common
        if git("merge-base", main_sha, head).returncode == 0:
            break
        if git("rev-parse", "--is-shallow-repository").stdout.strip() != "true":
            break
        git("fetch", "--quiet", "--deepen=500", "origin", "main", f"refs/pull/{number}/head")
    merged = git("merge-tree", "--write-tree", main_sha, head)
    if merged.returncode == 1:
        return None, "", "it does not merge with main without conflicts"
    if merged.returncode != 0 or not merged.stdout.split():
        return None, "", ("git could not merge it with main here to run the checks on "
                          "(it takes git 2.38 or later, and a clone that has their common ancestor): "
                          "merge main into the branch instead")
    made = git("commit-tree", merged.stdout.split()[0], "-p", main_sha, "-p", head,
               "-m", f"check_pr: what merging #{number} would put on main")
    if made.returncode != 0 or not made.stdout.strip():
        return None, "", "git could not record the merge with main to run the checks on"
    return made.stdout.strip(), f"the merge with main ({main_sha[:7]})", ""


def merges_to_the_tree_of(number: int, head: str, main_sha: str, behind: int, ran_on: str) -> bool:
    """Whether `gh pr merge` would put on main, file for file, the tree of `ran_on`.

    Two trees are the same when git gives them the same name, so this is one
    comparison and cannot be nearly right. Anything it cannot find out (a
    conflict, a clone too shallow to hold `ran_on`) is a no.
    """
    made, _called, _why_not = tree_to_merge(number, head, main_sha, behind)
    if made is None:
        return False
    merged, ran = git("rev-parse", f"{made}^{{tree}}"), git("rev-parse", f"{ran_on}^{{tree}}")
    return merged.returncode == 0 and ran.returncode == 0 and merged.stdout.strip() == ran.stdout.strip() != ""


def run_says(runs: list[dict]) -> str:
    """'green', 'failed' or '' for the check runs of a commit, as the landing
    session's tool reads them (tools/watch/watch.sh, `green`): green when
    every one has ended and passed, ten or more, or two or more passed and
    the rest were skipped, which is the short run of a push. Failed when
    one failed or ran out of time. A run the next push cancelled, one that
    is still going and no run at all say nothing.
    """
    ended = [(run.get("conclusion") or "").lower() for run in runs if (run.get("status") or "").lower() == "completed"]
    if any(conclusion in ("failure", "timed_out") for conclusion in ended):
        return "failed"
    if len(ended) != len(runs) or any(conclusion not in ("success", "skipped") for conclusion in ended):
        return ""
    passed = ended.count("success")
    return "green" if passed >= (2 if "skipped" in ended else 10) else ""


def code_was_green(head: str, main_sha: str, says, run_git=None) -> str | None:
    """For a head commit with no CI run of its own: the commit before it on
    its branch whose run passed and whose code the head's code is, or None.

    The head's code is that commit's when the head is that commit with
    `main` merged in by git alone, where `main` was merged since, and with
    documents only changed on top: a conflict in ROADMAP.md put right, a
    write-up finished, an empty commit. The landing session asks this before
    it takes such a head (tools/watch/watch.sh, `code_was_green`, the same
    steps), and the run on the lot is the head's test.

    Asked here since 28 November 2026, so that an agent is told what the
    landing session does. That morning #492 was in conflict with `main` in
    one row of ROADMAP.md; its agent merged `main` and put the row right
    under the mark that skips CI, as "Working together" says to, and `landed
    492` answered "the landing session does not take #492 as it is: no CI
    run on its head commit". The agent pushed an empty commit for a run. The
    lot was built half a minute after that push; built before it, the push
    would have moved the head under the lot. `merge N` said "not ready" of
    such a head as well.

    `says(commit)` is `run_says` of a commit's check runs. Only the clone is
    asked otherwise: the caller has fetched the head and `main`. Whatever
    git cannot tell here (a clone too shallow to hold the commits) is a no.
    """
    run_git = run_git or git
    chain = run_git("rev-list", "--first-parent", "-8", head)
    if chain.returncode != 0:
        return None
    green = None
    for sha in chain.stdout.split()[1:]:
        if run_git("merge-base", "--is-ancestor", sha, main_sha).returncode == 0:
            return None                 # a commit of main: nothing of the branch's own was ever tested
        said = says(sha)
        if said == "failed":
            return None
        if said == "green":
            green = sha
            break
    if green is None:
        return None
    base = run_git("merge-base", head, main_sha)
    if base.returncode != 0 or not base.stdout.strip():
        return None
    if run_git("merge-base", "--is-ancestor", base.stdout.strip(), green).returncode == 0:
        made = run_git("rev-parse", f"{green}^{{tree}}")        # main was not merged in since the run
    else:
        # What git alone makes of the two. With a conflict it ends in 1 and
        # still names a tree, the conflict's marks in it: the head may differ
        # from that in the document the conflict was in.
        made = run_git("merge-tree", "--write-tree", green, base.stdout.strip())
    if made.returncode not in (0, 1) or not made.stdout.split():
        return None
    differ = run_git("diff", "--name-only", made.stdout.split()[0], f"{head}^{{tree}}")
    if differ.returncode != 0 or not all_of(DOCUMENT, [name for name in differ.stdout.splitlines() if name]):
        return None
    return green


LEANS: dict[tuple[str, str], str | None] = {}


def leans_on(number: int, head: str, main_sha: str) -> str | None:
    """`code_was_green` of #number's head commit, which has no run: the head
    and `main` are fetched first, and the answer is kept, because `landed N`
    asks once a minute."""
    key = (head, main_sha)
    if key in LEANS:
        return LEANS[key]
    found = None
    if fetched(f"refs/pull/{number}/head") == head:
        if git("cat-file", "-e", f"{main_sha}^{{commit}}").returncode != 0:
            fetched("main")
        for _ in range(4):      # a sandbox's clone is shallow: go back until the two have an ancestor in common
            if git("merge-base", main_sha, head).returncode == 0:
                break
            if git("rev-parse", "--is-shallow-repository").stdout.strip() != "true":
                break
            git("fetch", "--quiet", "--deepen=500", "origin", "main", f"refs/pull/{number}/head")
        found = code_was_green(head, main_sha, lambda sha: run_says(
            (gh_json("api", f"{REPO}/commits/{sha}/check-runs?per_page=100") or {}).get("check_runs", [])))
    LEANS[key] = found
    return found


def telling_lines(output: str, most: int = 4) -> list[str]:
    """Of what a check printed when it failed, the lines that say why: its
    first line with FAIL; or, of a check that says `NO  N thing(s) wrong`
    and lists them under it (check_suites.py), each of those, `most` at
    most; or else its last line. Each cut to 200 characters.

    Until 2 December 2026 it was the first FAIL line or the last line, and
    of #653's suite, which had six `TEST(` and four `#include` lines, the
    last line named the `#include` and nothing named the other."""
    lines = [line.strip() for line in output.strip().splitlines() if line.strip()] or ["no output"]
    failed = [line for line in lines if "FAIL" in line]
    if failed:
        return [failed[0][:200]]
    for at, line in enumerate(lines):
        if re.match(r"NO\b", line) and lines[at + 1:]:
            under = lines[at + 1:]
            more = [f"and {len(under) - most} more"] if len(under) > most else []
            return [text[:200] for text in under[:most]] + more
    return [lines[-1][:200]]


def quick_checks(tree: str, main_sha: str) -> list[str]:
    """The four steps of CI that read documents, run on a commit: what failed.

    In a scratch worktree, with that tree's own copies of the scripts, which
    is what CI will run once it is merged. The worktree is removed afterwards.
    """
    failures: list[str] = []
    with tempfile.TemporaryDirectory(prefix="check_pr-") as scratch:
        where = Path(scratch) / "tree"
        made = subprocess.run(("git", "worktree", "add", "--detach", "--quiet", str(where), tree),
                              cwd=ROOT, capture_output=True, text=True)
        if made.returncode != 0:
            return [f"could not check out {tree[:7]}: {(made.stderr.strip().splitlines() or ['git worktree add failed'])[-1]}"]
        try:
            for name, arguments in QUICK_CHECKS:
                if not (where / arguments[0]).is_file():
                    failures.append(f"{arguments[0]} is not in that tree")
                    continue
                run = subprocess.run((sys.executable, *(argument.format(main=main_sha) for argument in arguments)),
                                     cwd=where, capture_output=True, text=True)
                if run.returncode != 0:
                    failures += [f"{name} fails: {line}" for line in telling_lines(run.stdout + run.stderr)]
        finally:
            subprocess.run(("git", "worktree", "remove", "--force", str(where)), cwd=ROOT, capture_output=True)
            subprocess.run(("git", "worktree", "prune"), cwd=ROOT, capture_output=True)
    return failures


class Watch(NamedTuple):
    """What the board says about a watch."""
    state: str                  # "on"; "off" and "none": no watch; "over": its time is up; "quiet": nobody is looking
    name: str                   # the landing session's name, "" when the board has no status comment
    until: datetime | None
    looked: datetime | None
    comment: dict | None        # the status comment, as `gh pr view --json comments` gives it

    @property
    def on(self) -> bool:
        return self.state == "on"

    def says(self) -> str:
        if self.state == "on":
            return (f"a watch is on until {self.until:%H:%M} UTC on {self.until.day} {self.until:%B} "
                    f"({self.name} last looked at {self.looked:%H:%M})")
        if self.state == "over":
            return (f"no watch is on: the one {self.name} began was to end at "
                    f"{self.until:%H:%M} UTC on {self.until.day} {self.until:%B}")
        if self.state == "quiet":
            return (f"no watch is on: the board says one is, but {self.name} has not looked since "
                    f"{self.looked:%H:%M} UTC on {self.looked.day} {self.looked:%B}, "
                    f"more than {QUIET_AFTER_MINUTES} minutes ago")
        return "no watch is on"


def first_line(comment: dict) -> str:
    return (comment.get("body") or "").replace("\r\n", "\n").lstrip().split("\n", 1)[0]


def watch_state(comments: list[dict], now: datetime) -> Watch:
    """Whether a watch is on at `now`: the last status comment on the board decides."""
    for comment in reversed(comments):
        line = first_line(comment)
        off = WATCH_OFF_RE.match(line)
        if off:
            return Watch("off", off.group(1), None, None, comment)
        on = WATCH_ON_RE.match(line)
        if on:
            until = datetime.strptime(on.group(2), STAMP).replace(tzinfo=timezone.utc)
            looked = datetime.strptime(on.group(3), STAMP).replace(tzinfo=timezone.utc)
            if until <= looked:
                # "ON until 17:00, last look 17:06": written when its own end
                # was past, which the landing session's tool refuses to do. A
                # session that was not the landing session did, twice, on 28
                # November (`not_the_landing_session`). It is nobody's watch:
                # the status before it counts.
                continue
            if now >= until:
                state = "over"
            elif now - looked > timedelta(minutes=QUIET_AFTER_MINUTES):
                state = "quiet"
            else:
                state = "on"
            return Watch(state, on.group(1), until, looked, comment)
    return Watch("none", "", None, None, None)


def ended_at(watch: Watch) -> datetime | None:
    """When the watch the board had last came to its end: the minute of its
    OFF line; the hour it was announced to, when that passed with no OFF
    line; the minute it went quiet. None while one is on, and when the
    board never had one or its OFF line gives no minute."""
    if watch.state == "off" and watch.comment is not None:
        found = WATCH_OFF_AT_RE.match(first_line(watch.comment))
        return datetime.strptime(found.group(1), STAMP).replace(tzinfo=timezone.utc) if found else None
    if watch.state == "over":
        return watch.until
    if watch.state == "quiet" and watch.looked is not None:
        return watch.looked + timedelta(minutes=QUIET_AFTER_MINUTES)
    return None


def waits_on_until(watch: Watch, now: datetime) -> datetime | None:
    """Until when the agent of a finished pull request waits on though no
    watch is on: WAIT_ON_MINUTES after the last one ended. None when that
    is past, when a watch is on, and when there never was one."""
    ended = ended_at(watch)
    if ended is None:
        return None
    until = ended + timedelta(minutes=WAIT_ON_MINUTES)
    return until if now < until else None


def sent_back(comments: list[dict], number: int) -> tuple[str, str] | None:
    """(the head commit #number was sent back at, what was written), from the last such comment."""
    for comment in reversed(comments):
        found = YOURS_AGAIN_RE.match(first_line(comment))
        if found and int(found.group(1)) == number:
            return found.group(2), (comment.get("body") or "").strip()
    return None


def taken_at(comments: list[dict], number: int) -> str | None:
    """The head commit at which the landing session last said it had taken
    #number into a lot, or None when it has not, or has sent it back since.

    The landing session takes some heads that have no green run of their own:
    one whose code is code that was green, merged with `main` by git alone
    and changed since in documents only (tools/watch/watch.sh,
    `code_was_green`). The run on the lot is the test of such a head. Its
    agent, asking `landed N`, was told "the landing session does not take #N
    as it is: no CI run on its head commit", and the natural answer to that
    is a push, which moves the head out from under the lot."""
    listed = re.compile(rf"#{number} \(`([0-9a-f]{{7,40}})`\)")
    for comment in reversed(comments):
        line = first_line(comment)
        back = YOURS_AGAIN_RE.match(line)
        if back and int(back.group(1)) == number:
            return None
        if LOT_RE.match(line):
            found = listed.search(line)
            if found:
                return found.group(1)
    return None


def rollup(checks: list[dict] | None) -> tuple[str, list[str]]:
    """'passed', 'short', 'failed', 'running' or 'none' for the checks GitHub lists
    for a pull request's head (`statusCheckRollup`), and the ones that are not green.

    The same answer as `check_runs`, from the other API: `gh pr view --json`
    asks GraphQL, whose limit is not the one `gh run view` and `gh api repos/…`
    share (AGENTS.md, \"The turn, and what a merge does to it\").
    """
    latest: dict[str, dict] = {}
    for entry in sorted(checks or [], key=lambda c: c.get("startedAt") or ""):
        latest[entry.get("name") or entry.get("context") or "?"] = entry    # a job run again: its last attempt

    def verdict(check: dict) -> str:
        return (check.get("conclusion") or check.get("state") or "").lower()

    return state_of([(name, (check.get("status") or "completed").lower(), verdict(check))
                     for name, check in latest.items()])


def why_not_taken(pr: dict, comments: list[dict], leans=None, retired: dict[str, tuple[str, str]] | None = None) -> str:
    """Why the landing session leaves a pull request alone during a watch; "" when it takes it.

    Taken is: finished, green on the head, not in conflict with `main`, and
    not sent back at this very head. Nobody has to ask: on the night of 22
    November three finished and green pull requests stood for up to an hour
    and three quarters while a watch was on, because their agents were to try
    twice themselves first and then write a line, and their turns had ended.

    `leans(pr)` says whether a head with no run is a green commit with
    `main` merged in by git alone (`leans_on`): the landing session takes
    such a head, and since 28 November 2026 this says so too.
    """
    if NOT_A_CLAIM_RE.match(pr["title"]):
        return "it is the board or a watch"
    was = (retired or {}).get((claim_of(pr).get("agent") or "").lower())
    if was:
        # Before anything else: finished and green, it is still not taken.
        return (f"its `Agent:` line names {was[0]}, a chat the person retired on {was[1]} (`{RETIRED}`): "
                f"it is not taken, and the person is told")
    if pr["title"].startswith("WIP"):
        return "its title still begins with WIP:"
    if pr.get("isDraft"):
        # Said by itself: on 24 November #385 was a draft whose title had
        # lost its WIP:, its agent was told "its title still begins with
        # WIP:", and the landing session's own tool, which read titles
        # only, took it into a lot. GitHub merges no draft.
        return f"it is a draft: `gh pr ready {pr['number']}` when it is finished"
    if pr.get("files") == []:
        # A claim whose title says nothing of work in progress. #423 was
        # opened at 06:19 UTC on 25 November as "Claim: full <html> root
        # layout box ...", one empty commit, and four minutes later stood
        # in the landing session's list as "main is in the head: it can be
        # merged as it is, at once". Merged, it would have ended its
        # agent's branch before the work began.
        return ("it changes no file: there is nothing in it to land. If it is a claim, its title begins with "
                "WIP: until the work is finished and pushed")
    taken = taken_at(comments, pr["number"])
    if taken and pr["headRefOid"].startswith(taken):
        return ""       # the landing session has said so, of this very head
    state, bad = rollup(pr.get("statusCheckRollup"))
    if state == "none":
        if pr.get("mergeStateStatus") == "BLOCKED":
            # The rule on `main` (28 November 2026, 11:28 UTC): GitHub merges
            # no head without a passed run, a change to documents like any
            # other. Until then such a head was taken, the lot's run being
            # its run, and this went on saying so. #548, three documents,
            # every push under the mark, stood here as "the landing session
            # takes these" at 14:39 that day while the landing session's
            # own tool left it out without a word.
            return ("no CI run on its head commit, and since the rule on main GitHub merges none without: every push "
                    "to it carried the mark that skips CI. Push a commit without the mark (an empty one will do)")
        files = [entry["path"] for entry in pr.get("files") or []]
        if not (files and all_of(DOCUMENT, files)):     # documents only: the lot's run is its run
            if leans is None or not leans(pr):
                return "no CI run on its head commit"
    elif state == "running":
        # Taken all the same, since 24 November 2026: its own run and the
        # lot's go side by side, and it lands when the lot's has passed.
        # Waiting for its own first put a run's length in front of every
        # lot. If its own run fails it leaves the lot.
        pass
    elif state == "failed":
        return "CI failed on its head commit (" + "; ".join(bad[:3]) + ")"
    if pr.get("mergeable") == "CONFLICTING":
        return "it conflicts with main"
    back = sent_back(comments, pr["number"])
    if back and pr["headRefOid"].startswith(back[0]):
        return f"it was sent back at this head commit ({back[0][:7]}) and has not changed since"
    return ""


def board_number(prs: list[dict]) -> int | None:
    """The board: the open pull request whose title begins with `BOARD:`.

    `CHECK_PR_BOARD=N` in the environment names another pull request instead.
    That is for trying these commands out without telling every agent that a
    watch is on: the status comments are then read from #N and written there.
    """
    if os.environ.get("CHECK_PR_BOARD", "").isdigit():
        return int(os.environ["CHECK_PR_BOARD"])
    return next((pr["number"] for pr in sorted(prs, key=lambda pr: pr["number"])
                 if NEVER_MERGED_RE.match(pr["title"])), None)


def rewrites(last: Watch, until: datetime | None) -> bool:
    """Whether a status is written over the last status comment, not under it.

    A look of the same watch (the same end) rewrites its comment, and so does
    the end of a watch; a new watch gets a comment of its own, at the foot of
    the board where it is seen. `until` is None for the end of a watch.

    A watch that is on and is given another end is that watch with its hour
    moved (tools/watch/watch.sh `hour`: once a watch), and its comment is
    rewritten as well. Until 5 December 2026 another end always meant a new
    watch. That day's watch moved its hour at 09:51 UTC from 10:00 to 10:20:
    a second status was written at the foot of the board, and the first went
    on saying "WATCH ON until 10:00, last look 09:50" above it until the
    landing session changed it by hand after the watch. No agent's answer
    hung on it, since the last status decides; a person reading the board
    saw two watches. A watch nobody ended (its time is up, or nobody has
    looked for half an hour) is not on, and what follows it is a new watch.
    """
    if last.comment is None or last.state in ("off", "none"):
        return False
    return until is None or last.until == until or last.state == "on"


def stray_status(comments: list[dict], comment: dict | None) -> dict | None:
    """The status that stands under `comment` on the board and is not it; None
    when `comment` is the last line there that begins as a status does.

    `watch_state` reads past a status that was over when it was written. A
    checkout from before 28 November 2026, 17:47 UTC, does not: for it the
    last such line decides, whoever wrote it. So the landing session's own
    status has to be the last one, for every reader.

    The mend of 28 November had this wrong for a night. Until then the
    landing session's next look took the stray line for the last status,
    saw another end than its own, and wrote a new status under it: that is
    what ended the two stretches of that day, after 91 seconds and after
    three minutes and a half. With the mend it read past the stray line,
    found its own status above it, and rewrote that one where it stood. An
    agent on an older checkout would have been told "no watch is on" until
    the watch ended. Nobody wrote such a line in that time. It was found
    the next morning by asking what the mend had changed for a reader that
    did not have it.
    """
    for other in reversed(comments):
        line = first_line(other)
        if WATCH_OFF_RE.match(line) or WATCH_ON_RE.match(line):
            return None if other is comment else other
    return None


BOARD_TAIL = ("query($owner:String!,$name:String!,$number:Int!){repository(owner:$owner,name:$name){"
              "pullRequest(number:$number){comments(last:100){totalCount nodes{body url createdAt author{login}}}}}}")


def board_tail(number: int) -> tuple[list[dict], bool] | None:
    """The last hundred comments of the board, oldest first, and whether
    they are all of it; None when the answer cannot be read.

    One answer of GitHub's. `gh pr view --json comments` fetches a hundred
    comments at a time from the top: with 461 on the board (29 November
    2026) that was five answers, 4.8 seconds and 332 KB, where this is 0.8
    seconds and 46 KB, and it grows with every watch. `landed N --wait`
    reads the board once a minute for every agent that waits.
    """
    answer = gh("api", "graphql", "-f", f"query={BOARD_TAIL}", "-F", "owner={owner}", "-F", "name={repo}",
                "-F", f"number={number}", check=False)
    try:
        found = ghjson.loads(answer)["data"]["repository"]["pullRequest"]["comments"]
        nodes, total = found["nodes"], found["totalCount"]
    except (ValueError, KeyError, TypeError):
        return None
    if not isinstance(nodes, list) or not isinstance(total, int) or not all(isinstance(node, dict) for node in nodes):
        return None
    return nodes, total <= len(nodes)


def tail_answers(tail: list[dict], whole: bool, back_to: str | None, now: datetime) -> bool:
    """Whether the end of the board says what all of it would.

    Two things are asked of the board. Whether a watch is on: the last
    status decides, so an end of the board that holds a status holds the
    one that decides. And what the landing session wrote of a pull request
    (that it took it into a lot, that it sent it back): no such line is
    older than the pull request, so an end that begins before the pull
    request was opened (`back_to`, as GitHub writes a time) holds them all.
    `back_to` is None when nothing is asked of any pull request.

    When the end is not enough the whole board is read, as it always was.
    """
    if whole:
        return True
    if watch_state(tail, now).state == "none":
        return False                                    # the last status is further up, or there is none
    return back_to is None or (tail[0].get("createdAt") or "~") <= back_to


def asked_back_to(prs: list[dict]) -> str | None:
    """When the oldest pull request was opened of which the board is asked
    anything (`why_not_taken` asks of none that is the board, a watch, under
    `WIP:` or a draft); None when there is none. "" (the whole board) when
    one of them does not say when it was opened."""
    asked = [pr.get("createdAt") or "" for pr in prs
             if not NOT_A_CLAIM_RE.match(pr["title"]) and not pr["title"].startswith("WIP") and not pr.get("isDraft")]
    return min(asked) if asked else None


def board_comments(number: int | None, pauses: tuple[int, ...] = (0, 3, 8), back_to: str | None = "") -> list[dict] | None:
    """The comments of the board, oldest first; None when they cannot be read.

    The last hundred when they say what all of it would (`tail_answers`;
    `back_to` "" asks for the whole board), and all of it otherwise.

    Asked three times before it gives up, a few seconds apart: one answer
    that fails is GitHub's moment, not the board's (`board_state`).
    """
    if number is None:
        return None
    if back_to != "":
        tail = board_tail(number)
        if tail is not None and tail_answers(tail[0], tail[1], back_to, now_utc()):
            return tail[0]
    for pause in pauses:
        time.sleep(pause)
        try:
            return ghjson.loads(gh("pr", "view", str(number), "--json", "comments", check=False))["comments"]
        except (ValueError, KeyError):
            continue
    return None


def board_state(board: int | None, comments: list[dict] | None) -> str:
    """`read`; `none`: there is no board, so no watch can be on; `unread`:
    there is one, and its comments could not be read, so nothing is known.

    The two were one answer until 28 November 2026, "the board could not be
    read ... taken as none", and on it `merge N` started every job of CI
    and said "ready", and `landed N` said "Merge it yourself". The board is
    one pull request with some 450 comments, read whole by every agent that
    waits, once a minute; one such read that fails is not a watch that has
    ended. It was found while looking for what had told #547's agent, at
    17:07 that day, that no watch was on. That was something else (a status
    that was not the landing session's: `not_the_landing_session`); this was
    tried against a `gh` that fails the one read, and `merge N` asked for
    the label that starts every job, of a pull request that was in a lot.
    """
    if board is None:
        return "none"
    return "unread" if comments is None else "read"


UNREAD = ("the board (#{board}) could not be read, three times over, so it cannot be seen whether a watch is on. "
          "Nothing was started, and nothing is to be merged on this answer: ask again in a minute")


def now_utc() -> datetime:
    return datetime.now(timezone.utc)


WATCH_PRS = "number,title,body,headRefOid,files,isDraft,mergeable,mergeStateStatus,statusCheckRollup,createdAt"


def show_watch() -> int:
    """Whether a watch is on, and what the landing session would take now."""
    prs = gh_json("pr", "list", "--state", "open", "--limit", "100", "--json", WATCH_PRS)
    board = board_number(prs)
    comments = board_comments(board, back_to=asked_back_to(prs))
    if comments is None:
        print("the board could not be read (an open pull request whose title begins with BOARD:)")
        return 2
    watch = watch_state(comments, now_utc())
    print(f"{watch.says()}  (the board is #{board})")
    main_sha = main_commit()
    retired = retired_names(main_table(main_sha, RETIRED))
    taken, left = [], []
    for pr in sorted(prs, key=lambda pr: pr["number"]):
        if NOT_A_CLAIM_RE.match(pr["title"]):
            continue
        why = why_not_taken(pr, comments, lambda pr: leans_on(pr["number"], pr["headRefOid"], main_sha), retired)
        how = ""
        if not why:
            # GitHub says UNKNOWN for most pull requests it has not been asked
            # about lately: whether this one still merges is asked of git.
            head = pr["headRefOid"]
            if fetched(f"refs/pull/{pr['number']}/head") != head:
                why = "its head commit could not be fetched"
            else:
                behind, conflict = staleness(head, main_sha)
                why = conflict
                how = ("main is in the head: it can be merged as it is, at once" if behind == 0
                       else f"{behind} commit(s) behind main, and it merges: into the lot")
        (left if why else taken).append((pr, why or how))
    print("\nfinished and mergeable, CI green or still going" + (": the landing session takes these" if watch.on else
                                                                ": theirs to merge, or the next watch's")
          + ("" if taken else "\n    (none)"))
    for pr, text in taken:
        print(f"    #{pr['number']} [{claim_of(pr).get('agent') or '-'}] {pr['headRefOid'][:7]}  {text}")
    print("\nnot now" + ("" if left else "\n    (none)"))
    for pr, text in left:
        print(f"    #{pr['number']} [{claim_of(pr).get('agent') or '-'}] {pr['headRefOid'][:7]}  {text}")
    broken = main_run_note()
    if broken:
        # The landing session's `watch.sh look` shows the lines of this that are new.
        print(f"\n!! {broken}")
    return 0 if watch.on else 1


def write_status(first: str, rest: str, until: datetime | None, name: str) -> int:
    """Write the status comment of the board: rewrite the one of this watch, or add one."""
    prs = gh_json("pr", "list", "--state", "open", "--limit", "100", "--json", "number,title")
    board = board_number(prs)
    comments = board_comments(board, back_to=None)      # the status only: nothing is asked of a pull request
    if comments is None:
        sys.exit("the board could not be read (an open pull request whose title begins with BOARD:)")
    body = first + ("\n\n" + rest if rest else "")
    last = watch_state(comments, now_utc())
    refusal = anothers_watch(last, name)
    if refusal:
        sys.exit(refusal)
    stray = stray_status(comments, last.comment) if rewrites(last, until) else None
    if stray is not None:
        # Written anew at the foot, where every reader looks (`stray_status`).
        print(f"!! a status that is not this watch's stands under it on the board: \"{first_line(stray)[:90]}\" "
              f"({(stray.get('url') or '').rsplit('issuecomment-', 1)[-1]}). An agent whose checkout is older than "
              "28 November reads that one. This status was written anew under it; mark that comment as what it is "
              "(PATCH its text so that it no longer begins as a status does), and ask on the board whose it was")
        gh("pr", "comment", str(board), "--body", body)
    elif rewrites(last, until):
        ident = (last.comment.get("url") or "").rsplit("issuecomment-", 1)[-1]
        if not ident.isdigit():
            sys.exit(f"the status comment has no number in its address: {last.comment.get('url')}")
        gh("api", "-X", "PATCH", f"{REPO}/issues/comments/{ident}", "-f", f"body={body}", "--silent")
    else:
        gh("pr", "comment", str(board), "--body", body)
    print(first)
    return 0


def not_the_landing_session(environment: dict, end: datetime | None, now: datetime) -> str | None:
    """Why `watch --beat` or `watch --off` writes nothing; None when it may.

    The status comment is the landing session's, and every agent's answer
    hangs on its last line. On 28 November 2026, while a watch was on until
    17:50, two more such comments were written under it, at 17:06:49 and at
    17:12:07: "WATCH ON until 17:00" and "until 17:10", each an hour that was
    past, by a session that was not the landing session and had taken the
    hour in `--beat "YYYY-MM-DD HH:MM"` for the time of the look, as
    AGENTS.md then worded it. For 91 seconds and then for three minutes and
    a half the last status on the board read as a watch that was over, and
    every agent that asked was told to merge its own. #547's did: it started
    every job on a head that was in a lot (the lot waited for that run) and
    merged `main` into it. #553's merged `main` in the second stretch, two
    minutes before it was taken; whether on that answer is not known.

    So: the landing session's tool says who it is (`tools/watch/watch.sh`
    sets CHECK_PR_LANDING), and an end that is not ahead is refused whoever
    asks. `end` is None for `--off`.
    """
    if environment.get("CHECK_PR_LANDING") != "1":
        return ("nothing was written. The watch's status on the board is the landing session's, written by "
                "`tools/watch/watch.sh` at every look; every agent's answer hangs on it. To read it: "
                "`python3 tools/ci/check_pr.py watch`")
    if end is not None and end <= now:
        return (f"nothing was written. --beat takes the hour the watch ENDS, and {end:{STAMP}} UTC is not ahead "
                f"(it is {now:{STAMP}}); the time of the look is written by itself. A status whose end is past "
                "tells every agent that no watch is on")
    return None


def anothers_watch(last: Watch, name: str) -> str | None:
    """Why `watch --beat` or `watch --off` under `name` writes nothing: the watch that is on is another's.

    Landing sessions are named in docs/rules/landing.md, "The landing
    sessions": Junco (since 8 December 2026), senior since 29 December
    2026 (the person's word that day: the first landing session is no
    longer a landing session and Virel stepped down from landing), and
    Chukar, the second lander under Junco's supervision, on the person's
    word of 29 December 2026 (the name verified before use); Chukar
    lands and changes nothing, as Junco did from 8 December 2026.
    There is still one status comment, and every agent's answer hangs
    on its last line. Two sessions that each write it
    would take it from one another at every look: the name and the hour would
    flip, and the first of the two to end would tell every agent "no watch is
    on" while the other's lot was in its run, which is how #547 came to merge
    `main` into heads that a lot was testing on 28 November (#478, #481).

    So a watch that is on is the one's whose name it bears, until that one
    ends it, its hour comes, or it has not looked for half an hour. The other
    is told so here, and works beside the watch without the status: it
    builds no lot and merges nothing.
    """
    if last.state == "on" and last.name and last.name != name:
        return (f"nothing was written. {last.name}'s watch is on until {last.until:{STAMP}} UTC (last look "
                f"{last.looked:{STAMP}}), and one watch at a time holds `main`: the one whose name the status "
                f"bears. Beside it you read, try and write notes, and you build no lot and merge nothing "
                f"(docs/rules/landing.md, \"The landing sessions\"). It is yours to start when the "
                f"board says OFF, when that hour has come, or when {last.name} has not looked for "
                f"{QUIET_AFTER_MINUTES} minutes")
    return None


def beat(until: str, name: str) -> int:
    """The landing session's: say that a watch is on until `until`, and that it has just looked."""
    try:
        end = datetime.strptime(until, STAMP).replace(tzinfo=timezone.utc)
    except ValueError:
        sys.exit(f"--beat takes the end of the watch as \"YYYY-MM-DD HH:MM\" (UTC), not {until!r}")
    refusal = not_the_landing_session(dict(os.environ), end, now_utc())
    if refusal:
        sys.exit(refusal)
    first = f"{name}: WATCH ON until {end:{STAMP}} UTC. Last look {now_utc():{STAMP}} UTC."
    return write_status(first, WATCH_ON_TEXT.format(quiet=QUIET_AFTER_MINUTES, name=name), end, name)


def watch_off(text: str, name: str) -> int:
    """The landing session's: say that the watch has ended, and what it did."""
    refusal = not_the_landing_session(dict(os.environ), None, now_utc())
    if refusal:
        sys.exit(refusal)
    first = f"{name}: WATCH OFF since {now_utc():{STAMP}} UTC. {text}".rstrip()
    return write_status(first, WATCH_OFF_TEXT, None, name)


# What a landing session writes by itself when it takes, lands or announces:
# news for nobody who waits with `landed N`, and nothing to answer.
# So is "Lander: #N: read. ..." (`watch.sh answer N`): the landing session's
# answer to a line of the agent's own, which wants no answer back.
NOTICE_RE = re.compile(r"^\w+: (#\d+ is (taken|carried)\b|#\d+: read\.|lot of \d\d:\d\d UTC:|landed, each as it was|WATCH (ON|OFF)\b)")
# How long `landed N` sleeps between two looks. One look is five answers of
# GitHub's and more, every session asks with the one account (5,000 an hour
# of each kind), and since 11 December 2026 an agent waits for as long as
# the watch is on, not for an hour: twelve agents at a look a minute would
# take more than half of what the landing session itself has to land with.
LANDED_POLL = 120
# How long the agent of a finished pull request goes on waiting with
# `landed N` after a watch has ended. On 11 December 2026 the person, whose
# rule it is that an agent does not end its turn while a watch can still
# send its pull request back, found that they were "still telling an AI
# agent to check what lander has told it". The rule was kept, and it leaked
# at every end of a watch: `landed N` said "no watch is on, end the turn"
# the minute the status said OFF, and that day the next watch began two or
# three minutes after the last one's end, three times out of five (04:30
# and 04:32, 06:35 and 06:38, 07:37 and 07:39; once 42 minutes, once six
# hours). #922 and #1000 were made ready at 07:36 and 07:35; whoever waited
# was told at 07:37 that no watch was on; and at 08:17 and 08:34 the watch
# that had begun at 07:39 sent both back to nobody. Four more went back
# that morning within an hour of a watch's end (#990, #975, #1021, #1007),
# and seven hours later none of the six had been answered.
# docs/rules/working-together.md, "A watch that ends does not end the wait".
WAIT_ON_MINUTES = 60
WATCH_OFF_AT_RE = re.compile(r"^\w+: WATCH OFF since (\d{4}-\d\d-\d\d \d\d:\d\d) UTC\b")


def notes_about(number: int, in_it: list[dict], board: list[dict], agent: str | None) -> list[str]:
    """What others wrote about #number since its agent's last word: in
    #number itself (`in_it`, as GitHub's REST lists comments) and on the
    board where a line names it (`board`, as GraphQL lists them). The last
    three, as `written_since` gives them; none when the agent has answered.

    Until 11 December 2026 `landed N` told an agent that waited one thing
    of all that a landing session writes: the board's `is yours again`.
    What a trial found beside another's watch, a question, "merge `main`,
    it conflicts since the last lot" (#1007, asked twice that night, and
    nobody was there), a `holds` with something to ask before the next
    slice: all of it stood in #N or on the board until the person woke its
    agent. A return is not listed here (`sent_back` says it, with what to
    do), nor what `taken`, `landed` and a watch's status say by themselves.
    """
    names = re.compile(rf"#{number}(?!\d)")
    about = [{"created_at": c.get("created_at") or "", "body": c.get("body") or ""} for c in in_it]
    about += [{"created_at": c.get("createdAt") or "", "body": c.get("body") or ""} for c in board
              if names.search(c.get("body") or "")]
    about = [c for c in about if not NOTICE_RE.match(c["body"].lstrip()) and not YOURS_AGAIN_RE.match(first_line(c))]
    about.sort(key=lambda c: c["created_at"])
    return written_since(about, agent)


def joined(earlier: list[dict], tail: list[dict]) -> list[dict] | None:
    """The board as it was read before (`earlier`, oldest first) with its
    last hundred comments as they are now (`tail`); None when the tail does
    not reach back to where `earlier` ends, and the board is read anew.

    `landed N` reads the board at every look. For a pull request older than
    the board's last hundred comments that was the whole board each time
    (some thirty answers of GitHub's on 11 December 2026, for one look of
    one agent): now the whole once, and its end after that.
    """
    if not earlier or not tail:
        return earlier or tail
    urls = {c.get("url") for c in tail}
    if earlier[-1].get("url") not in urls and (tail[0].get("createdAt") or "~") > (earlier[-1].get("createdAt") or ""):
        return None
    return [c for c in earlier if c.get("url") not in urls] + tail


def check_landed(number: int, wait: int) -> int:
    """For the agent of #number, during a watch: wait for the landing session's answer.

    0: it has landed. 1: it is yours again (sent back, or not something the
    landing session takes), and why. 2: no watch is on, and #N waits for the
    next one (until 10 December 2026: "merge it yourself").
    3: still waiting when the time given was up; run it again.
    4: something was written about it, in #N or on the board, that its agent
    has not answered (`notes_about`): read it, answer, run this again.
    """
    deadline = time.monotonic() + wait
    read_before: list[dict] | None = None
    while True:
        pr = gh_json("pr", "view", str(number), "--json", WATCH_PRS + ",state,mergedAt")
        if pr["state"] == "MERGED":
            print(f"#{number} has landed: merged at {pr['mergedAt'][11:16]} UTC. Its branch is `pr_merged`; "
                  "your next task begins with the person's Continue.")
            return 0
        if pr["state"] != "OPEN":
            print(f"#{number} is {pr['state'].lower()}")
            return 1
        prs = gh_json("pr", "list", "--state", "open", "--limit", "100", "--json", "number,title")
        board = board_number(prs)
        comments = None
        if read_before and board is not None:
            tail = board_tail(board)
            comments = joined(read_before, tail[0]) if tail is not None else None
        if comments is None:
            comments = board_comments(board, back_to=pr.get("createdAt") or "")
        read_before = comments or read_before
        if board_state(board, comments) == "none":
            print("there is no board (an open pull request whose title begins with BOARD:), so no watch can be on, "
                  f"and {NOBODY_MERGES}. Leave #{number} as it is, end the turn and tell the person that there is no board.")
            return 2
        if comments is None:
            if time.monotonic() >= deadline:
                print(UNREAD.format(board=board) + f" (`python3 tools/ci/check_pr.py landed {number}`).")
                return 3
            time.sleep(min(LANDED_POLL, max(1, deadline - time.monotonic())))
            continue
        back = sent_back(comments, number)
        if back and pr["headRefOid"].startswith(back[0]):
            print(f"#{number} is yours again. The landing session wrote:\n\n{back[1]}\n\n"
                  f"Read the note above that line in #{number} first (`gh pr view {number} --comments`): the cases, "
                  "what a mend wants asked, the page. "
                  f"Change it, push, make it ready again if that line made it a draft (`gh pr ready {number}`), "
                  "and let CI pass on the new head commit: it is taken again then. Then wait here again.")
            return 1
        notes = notes_about(number, comments_on(number), comments, claim_of(pr).get("agent"))
        if notes:
            print(f"written about #{number} since your last word there, in #{number} or on the board, and it is no return:\n\n"
                  + "\n".join(f"  {line}" for line in notes)
                  + f"\n\nRead it whole where it stands (`gh pr view {number} --comments`; the board is #{board}). "
                  "Do what it asks of you, if it asks something: when that means a push, take the pull request back first "
                  f"(`gh pr ready {number} --undo`, and `WIP:` in front of its title), and say so. In any case answer in "
                  f"#{number} in one line, your name first: what you read, and what you did. Then run this again: "
                  "these lines stay until you have answered, and the landing session sees from your line that somebody is there.")
            return 4
        watch = watch_state(comments, now_utc())
        if not watch.on:
            on_until = waits_on_until(watch, now_utc())
            if on_until is None:
                print(waits_for_a_watch(number, watch.says()))
                return 2
            # Between two watches: a return and a note were looked for above,
            # and the next watch's are found here as this one's were.
            if time.monotonic() >= deadline:
                print(between_watches(number, watch.says(), on_until))
                return 3
            time.sleep(min(LANDED_POLL, max(1, deadline - time.monotonic())))
            continue
        why = why_not_taken(pr, comments, lambda pr: leans_on(pr["number"], pr["headRefOid"], main_commit()),
                            retired_names(main_table(path=RETIRED)))
        if why and not why.startswith("CI is still running"):
            print(f"{watch.says()}, and the landing session does not take #{number} as it is: {why}")
            return 1
        if time.monotonic() >= deadline:
            print(f"{watch.says()}. #{number} has not landed yet"
                  + (f" ({why})" if why else "") + ": run this again, for as long as the watch is on. "
                  "The watch's end ends the wait, not an hour of yours: what comes back is mended while you are here.")
            return 3
        time.sleep(min(LANDED_POLL, max(1, deadline - time.monotonic())))


def waits_for_a_watch(number: int, says: str) -> str:
    """What the agent of a finished #number is told when no watch is on and
    none has been for WAIT_ON_MINUTES (or there never was one)."""
    return (f"{says}, and {NOBODY_MERGES}.\n"
            f"#{number} is finished and green, and the next watch takes it as it is: push nothing more to it, "
            "do not merge main into it,\n"
            f"end the turn and tell the person that #{number} is finished and waits for a watch. "
            "When the person writes to you again, whatever they write,\n"
            f"begin with `python3 tools/ci/check_pr.py`: its last lines say what a landing session has written about #{number} "
            "meanwhile. (AGENTS.md, \"Working together\", point 3.)")


def between_watches(number: int, says: str, until: datetime) -> str:
    """What the agent of a finished #number is told between two watches:
    the last one ended less than WAIT_ON_MINUTES ago."""
    return (f"{says}; the last one ended less than {WAIT_ON_MINUTES} minutes ago, and {NOBODY_MERGES}.\n"
            f"#{number} is finished and green, and the next watch takes it as it is: push nothing more to it, "
            "do not merge main into it.\n"
            f"Do not end the turn yet: a watch often follows another within minutes, and what it sends back reaches you only "
            f"while you are here. Run this again, until {until:%H:%M} UTC; after that it tells you to end the turn.")


def last_lines(number: int, watch: "Watch", now: datetime | None = None) -> str:
    """The last lines of `merge N` for an agent whose pull request is finished
    and green. Never "ready": until 10 December 2026 an agent was told
    `ready: gh pr merge N --merge` when no watch was on, and merged."""
    if watch.on:
        return (f"do not merge: {watch.says()}.\n"
                f"#{number} is finished and green, and the landing session takes it as it is: push nothing more to it,\n"
                f"do not merge main into it, and wait for the answer:  python3 tools/ci/check_pr.py landed {number}")
    if waits_on_until(watch, now or now_utc()) is not None:
        return (f"do not merge: {watch.says()}; the last one ended less than {WAIT_ON_MINUTES} minutes ago, and {NOBODY_MERGES}.\n"
                f"#{number} is finished and green, and the next watch takes it as it is: push nothing more to it,\n"
                f"do not merge main into it, and wait for it:  python3 tools/ci/check_pr.py landed {number}\n"
                "(it says when to stop waiting: a watch often follows another within minutes)")
    return "do not merge: " + waits_for_a_watch(number, watch.says())


def wip_still_on(number: int, title: str, draft: bool) -> str:
    """What `merge N` says of a title that begins with WIP:, with the command
    that takes it off.

    On 3 December 2026 #670 was made ready three times with `WIP:` in its
    title, at 02:42 (its agent made it a draft again a minute later), 04:03
    and 04:52 UTC, and its agent never renamed it: the pull request had no
    such event. After the third its agent wrote "WIP: is off the title and
    the pull request is ready". Whatever it ran for the title had changed
    nothing, and no rule and no tool named a command for it: this line said
    that the title still begins with WIP:, and stopped. To every tool the
    pull request was a claim that was no draft: at 04:06 the landing session
    made it a draft again and wrote "nothing else changes for you" to an
    agent that may have thought it had finished."""
    bare = re.sub(r"^WIP:?\s*", "", title)
    quoted = "'" + bare.replace("'", "'\\''") + "'"
    how = (f"When the work is finished, `python3 tools/ci/ghpost.py title {number} {quoted}` takes it off, and "
           f"`gh pr view {number} --json title,isDraft` shows whether it did: `gh pr edit` fails in the sandboxes "
           f"(\"Projects (classic) is being deprecated\", exit 1) and changes nothing")
    if draft:
        return f"the title still begins with WIP:. {how}"
    return (f"the title still begins with WIP:, and #{number} is no draft: it was made ready, and the title did not follow. "
            f"To every tool it is not finished, and the landing session makes it a draft again. {how}")


def check_merge(number: int, landing: bool = False) -> int:
    """`landing` is the landing session asking, about a pull request it is about
    to merge during its own watch: the answer is then the one given when no
    watch is on."""
    pr = gh_json("pr", "view", str(number), "--json",
                 "number,title,body,state,mergeable,mergeStateStatus,headRefOid,files,labels,isDraft,createdAt")
    report = Report()
    if pr["state"] != "OPEN":
        sys.exit(f"#{number} is {pr['state'].lower()}")
    if NEVER_MERGED_RE.match(pr["title"]):
        # Asked of #219 on 22 November, every question below answered "ok" and
        # the last line was "ready: gh pr merge 219 --merge".
        report.no(f"#{number} is the board: it is never merged, and never closed "
                  "(AGENTS.md, \"Working together\")")
        print("\nnot ready")
        return 1
    head = pr["headRefOid"]

    # Is a watch on? Then nobody merges but the landing session, and what is
    # asked here is whether #N is something it takes. Not asked of a watch's
    # own pull request, nor when the landing session is the one asking.
    open_prs = open_pull_requests()
    board = board_number(open_prs)
    comments = board_comments(board, back_to=pr.get("createdAt") or "")
    unread = board_state(board, comments) == "unread" and not landing
    watch = watch_state(comments or [], now_utc())
    # Since 10 December 2026 the one who asks merges in no case but two: a
    # landing session about a pull request of its lot (`--landing`), or about
    # its own WATCH pull request. Everybody else is asked what was asked while
    # a watch was on, whether one is on or not: is #N something a watch takes?
    watch_on = not landing and not NOT_A_CLAIM_RE.match(pr["title"])

    if pr["title"].startswith("WIP"):
        report.no(wip_still_on(number, pr["title"], bool(pr.get("isDraft"))))
    elif pr.get("isDraft"):
        report.no(f"the title has no WIP:, and #{number} is a draft: GitHub merges no draft, and the landing session "
                  f"takes none. `gh pr ready {number}` when it is finished")
    else:
        report.ok("the title has no WIP:")

    if pr["mergeable"] == "MERGEABLE":
        report.ok("GitHub reports it mergeable")
    else:
        report.no(f"GitHub reports {pr['mergeable']} (UNKNOWN right after a push: ask again in a few seconds)")

    main_sha = main_commit()
    gone = retired_note(claim_of(pr).get("agent"), retired_names(main_table(main_sha, RETIRED)))
    if gone:
        report.no(gone)
    behind, main_files = delta(head, main_sha)
    _ahead, pr_files = delta(main_sha, head)
    head_state, head_bad = check_runs(head)
    ran_on, ran_state, since = (None, "none", None) if head_state == "none" else (head, head_state, [])
    leaned = leans_on(number, head, main_sha) if head_state == "none" else None
    if leaned:
        # No run on the head, and its code is the code of a commit before it
        # whose run passed: `main` was merged in by git alone since, and
        # documents changed. (Some of that commit's jobs may have been
        # cancelled by a later push and passed in another run: "short" then.)
        there, _bad = check_runs(leaned)
        ran_on, ran_state, since = leaned, (there if there in ("passed", "short") else "short"), delta(leaned, head)[1]
    elif head_state == "none":
        # No run on the head: it was pushed with [skip ci], or the pull request
        # conflicted with main when it was pushed. Walk back along the branch
        # to the last commit that has one.
        sha = head
        for _ in range(30):
            parents = commit(sha)["parents"]
            if not parents:
                break
            sha = parents[0]["sha"]
            ancestor_state, _bad = check_runs(sha)
            if ancestor_state != "none":
                ran_on, ran_state, since = sha, ancestor_state, delta(sha, head)[1]
                break
    # Asked only where it can change the answer: main has moved, or the run
    # was on a commit before the head.
    same_tree = (ran_on is not None and ran_state == "passed" and (behind > 0 or ran_on != head)
                 and merges_to_the_tree_of(number, head, main_sha, behind, ran_on))
    lines, quick = ci_verdict(Evidence(head, behind, main_files, pr_files, head_state, head_bad,
                                       ran_on, ran_state, since, same_tree, bool(leaned)), watch_on)
    for ok, text in lines:
        (report.ok if ok else report.no)(text)
    # A rule of GitHub's on `main`, if the person has set one: asked of GitHub,
    # and the rule's own names only when it says no.
    github = pr.get("mergeStateStatus")
    unfinished = pr["title"].startswith("WIP") or bool(pr.get("isDraft"))
    required = required_checks() if github in ("BLOCKED", "BEHIND") and not unfinished else []
    refusal = rule_note(github, number, head, head_state, required, unfinished)
    if not unfinished and waits_at_the_gate(github, head_state, required):
        report.note(gate_note(number))
    if refusal and taken_while_it_runs(github, head_state, watch_on):
        report.note(f"GitHub reports BLOCKED until the run on {head[:7]} has passed: the rule on `main`. The landing "
                    f"session takes #{number} while that run goes, and merges it when it and the lot's have passed")
    elif refusal:
        report.no(refusal)
    if "short" in (head_state, ran_state) and not watch_on and not landing and not unread:
        # No watch is on, so this agent merges, and the whole of CI has not
        # run on what it would merge. Every run of a pull request is short
        # (.github/workflows/ci.yml) but the one that taking a label off
        # starts, when the title has no WIP:.
        labelled = any(label.get("name") == LOT_LABEL for label in pr.get("labels") or [])
        if pr["title"].startswith("WIP"):
            # Any run started now would be short again.
            report.note(f"every job of CI runs on #{number} once its title has no WIP: take the WIP: off, then ask again")
        elif head_state == "none" and carries_skip_mark(str((commit(head).get("commit") or {}).get("message") or "")):
            # Nothing starts a run on this head, the label neither.
            if not refusal:
                report.note(f"the head commit {head[:7]} carries the mark that skips CI, and nothing starts a run on such "
                            f"a commit: taking the label `{LOT_LABEL}` off does not either. Push a commit without the "
                            "mark (an empty one will do: `git commit --allow-empty -m \"Start CI on the head\"`), "
                            "and ask again when its run has passed: that starts every job")
        elif labelled:
            # Taking the label off starts every job.
            gh("api", "-X", "DELETE", f"{REPO}/issues/{number}/labels/{LOT_LABEL}", check=False)
            report.note(f"the label `{LOT_LABEL}` is off #{number} now, which starts every job of CI on {head[:7]}: "
                        f"ask again when they have ended (`gh pr checks {number}`). If none has started in a minute, "
                        "ask again, which starts them again: a push would start the short run and no more")
        else:
            # No label to take off. Putting the label on starts nothing;
            # taking it off starts every job.
            gh("api", "-X", "POST", f"{REPO}/issues/{number}/labels", "-f", f"labels[]={LOT_LABEL}", check=False)
            gh("api", "-X", "DELETE", f"{REPO}/issues/{number}/labels/{LOT_LABEL}", check=False)
            report.note(f"the run on {head[:7]} was the short one, as every run a push starts is. "
                        f"Every job of CI has been started on {head[:7]} now (the label `{LOT_LABEL}` was put on #{number} "
                        f"and taken off, which does it): ask again when they have ended (`gh pr checks {number}`). "
                        "If none has started in a minute, ask again, which starts them again: a push would start "
                        "the short run and no more")
    if quick:
        tree, called, why_not = tree_to_merge(number, head, main_sha, behind)
        if tree is None:
            report.no(why_not)
        else:
            failures = quick_checks(tree, main_sha)
            for failure in failures:
                report.no(f"on {called}: {failure}")
            if not failures:
                report.ok(f"on {called}, the checks that read documents pass: "
                          + ", ".join(name for name, _arguments in QUICK_CHECKS))
    elif asks_early(head_state, landing, head_state == "running" and not landing and job_passed(head, DOCUMENTS_JOB)):
        # CI has not said anything of this head yet. What its "Documentation
        # shape" will say is known here in a quarter of a minute, and the
        # agent that asks is still at work: in five minutes it may not be.
        tree, called, why_not = tree_to_merge(number, head, main_sha, behind)
        if tree is not None:
            for kind, text in early_lines(quick_checks(tree, main_sha), called):
                getattr(report, kind)(text)
    elif head_state == "failed":
        report.note(f"`python3 tools/ci/run_report.py {number}` says which step of that run failed, and with which lines")

    claim = claim_of(pr)
    main = on_main()
    if not claim["has_claim_lines"]:
        report.no("the text does not begin with the Task: and Files: lines and the line of its numbers "
                  "(`Phase and finding: this pull request's number`)" + lacking(claim))
    for problem in others_rows(number, head, main_sha):
        report.no(problem)
    for problem in task_left_as_it_was(claim.get("task"), main_table(main_sha), pr_files):
        report.no(problem)
    for problem in write_up_missing(number, claim["phase"], claim["finding"], pr_files):
        report.no(problem)
    for kind, mine in (("Phase", claim["phase"]), ("finding", claim["finding"])):
        if mine is None:
            continue
        written, remark = number_on_main(kind, mine, main)
        if written:
            report.no(f"{kind} {mine} is on main already")
        else:
            report.ok(f"{kind} {mine} is not on main")
            if remark:
                report.note(remark)
    for other in open_claims(open_prs):
        if other["number"] == number:
            continue
        for kind, key in (("Phase", "phase"), ("finding", "finding")):
            if claim[key] is not None and other[key] == claim[key]:
                who = "it moves" if other["number"] > number else "it was first: this one moves"
                (report.note if other["number"] > number else report.no)(f"#{other['number']} is open and says {kind} {claim[key]} too; {who}")
        both = same_files(claim["files"], other["files"])
        if both:
            report.note(f"#{other['number']} is open and names or changes {', '.join(both)}: whichever merges second merges the other")

    # The suites `main()` has a line for, and the files of tests/suites/.
    suites = len(re.findall(r"(?m)^    RUN_TEST\(", file_at("tests/test_suite.cpp", head))) + own_file_suites(head)
    # The figures a document publishes may carry a `<!--metrics:key/shape-->`
    # marker (tools/ci/check_numbers.py): an HTML comment naming the claim, which
    # a reader does not see and which must not read as a word of prose.
    readme = re.sub(r"<!--metrics:[^>]*-->", "", file_at("README.md", head))
    stated = {int(n) for n in re.findall(r"\| Engine unit tests \| (\d+) suites", readme)}
    stated |= {int(n) for n in re.findall(r"All (\d+) engine test suites passed", readme)}
    stated |= {int(n) for n in re.findall(r"# Run the (\d+) engine test suites", readme)}
    if stated == {suites}:
        report.ok(f"README.md says {suites} unit suites, and tests/ has {suites}")
    else:
        # Not a failure since 22 November: see the top of this file.
        report.note(f"tests/ has {suites} unit suites and README.md says {sorted(stated)}: "
                    "leave it, the landing session refreshes that count (AGENTS.md, \"Working together\")")

    if watch_on:
        back = sent_back(comments or [], number)
        if back and head.startswith(back[0]):
            report.no(f"the landing session sent it back at this head commit ({back[0][:7]}); what it wrote is on the "
                      f"board (`python3 tools/ci/check_pr.py landed {number}` prints it)")
    if unread:
        report.no(UNREAD.format(board=board))
    broken = main_run_note()
    if broken:
        report.note(f"!! {broken}")
    try:
        at = main_commit()
        for blocking, problem in done_task_problems(claim_of(pr), main_table(at), main_table(at, ARCHIVE)):
            (report.no if blocking else report.note)(problem)
    except SystemExit:
        pass                    # main's commit could not be asked for: the questions above have said so
    for line in written_note(number, claim_of(pr).get("agent")):
        print(line)
    if report.failed:
        print("\nnot ready")
        return 1
    if watch_on:
        print("\n" + last_lines(number, watch))
        return 3
    if watch.state in ("over", "quiet"):
        report.note(watch.says())
    if comments is None:
        report.note("there is no board (an open pull request whose title begins with BOARD:), so no watch can be on")
    print(f"\nready: gh pr merge {number} --merge, then watch `gh run list --branch main --limit 3` to the end "
          "(once a minute is enough)")
    return 0


LEANING_HEADS = [
    ("main merged in by git alone under the mark", True),
    ("...and an empty commit on top, for a run that has not come", True),
    ("...and a write-up finished on top", True),
    ("a conflict in ROADMAP.md put right in the merge", True),
    ("documents changed on the green commit, main not merged in", True),
    ("the merge changed a source file as well", False),
    ("a source file changed after the merge", False),
    ("a source file changed on the green commit, no run since", False),
    ("the run on the commit before it failed", False),
    ("no commit of the branch ever had a run", False),
    ("the run was two commits back and the one between was cancelled", True),
]


def leaning_heads() -> list[tuple[str, bool]]:
    """`code_was_green` asked of heads made for it, in a repository of its
    own: `main` with one commit after the fork, and a branch whose commit
    `green` has a run that passed."""
    with tempfile.TemporaryDirectory(prefix="check_pr-") as where:
        def run(*arguments: str) -> subprocess.CompletedProcess[str]:
            identity = {"GIT_AUTHOR_NAME": "check_pr", "GIT_AUTHOR_EMAIL": "check_pr@localhost",
                        "GIT_COMMITTER_NAME": "check_pr", "GIT_COMMITTER_EMAIL": "check_pr@localhost",
                        "GIT_CONFIG_GLOBAL": os.devnull, "GIT_CONFIG_SYSTEM": os.devnull}
            return subprocess.run(("git", *arguments), cwd=where, capture_output=True, text=True,
                                  env={**os.environ, **identity})

        def write(name: str, text: str) -> None:
            path = Path(where) / name
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_text(text)

        def commit(message: str, **files: str) -> str:
            for name, text in files.items():
                write(name.replace("__", "/").replace("_md", ".md").replace("_cpp", ".cpp"), text)
            run("add", "-A")
            run("commit", "-q", "--allow-empty", "-m", message)
            return run("rev-parse", "HEAD").stdout.strip()

        def branch(name: str, at: str) -> None:
            run("checkout", "-q", "-B", name, at)

        def merge_main(message: str = "Merge main [skip ci]") -> bool:
            return run("merge", "-q", "--no-ff", "-m", message, "main").returncode == 0

        run("init", "-q", "-b", "main")
        fork = commit("the fork", src__a_cpp="a\n", ROADMAP_md="| 23 | open: bodies, proxies |\n", README_md="readme\n")
        branch("work", fork)
        green = commit("the change", src__b_cpp="b\n")
        branch("main", fork)
        main = commit("another pull request lands", src__c_cpp="c\n", ROADMAP_md="| 23 | open: proxies |\n")
        says = {green: "green"}

        def asked(head: str, said: dict[str, str] | None = None) -> bool:
            found = code_was_green(head, main, lambda sha: (says if said is None else said).get(sha, ""), run)
            return found == green

        heads: list[bool] = []
        branch("merged", green)
        merge_main()
        merged = run("rev-parse", "HEAD").stdout.strip()
        heads.append(asked(merged))
        heads.append(asked(commit("Run CI over merged main")))
        heads.append(asked(commit("The write-up", docs__phases__5_md="done\n")))
        # both sides rewrote the row: git alone leaves the conflict's marks, the agent wrote the row
        branch("row", green)
        row = commit("The row [skip ci]", ROADMAP_md="| 23 | open: bodies |\n")
        conflict = not merge_main()
        heads.append(conflict and asked(commit("Merge main, the row put right [skip ci]", ROADMAP_md="| 23 | open: nothing |\n")))
        heads.append(asked(row))
        branch("evil", green)
        run("merge", "-q", "--no-ff", "--no-commit", "main")
        heads.append(asked(commit("Merge main [skip ci]", src__b_cpp="b, and more\n")))
        branch("later", merged)
        heads.append(asked(commit("One more thing [skip ci]", src__b_cpp="b, and more\n")))
        branch("more", green)
        heads.append(asked(commit("More [skip ci]", src__b_cpp="b, and more\n")))
        heads.append(asked(merged, {green: "failed"}))
        heads.append(asked(merged, {}))
        # a push that cancelled the run on the commit under it, then main merged in
        branch("cancelled", green)
        between = commit("A line of the write-up", docs__phases__5_md="begun\n")
        merge_main()
        heads.append(asked(run("rev-parse", "HEAD").stdout.strip(), {green: "green", between: ""}))
        return list(zip([name for name, _wanted in LEANING_HEADS], heads))


def self_test() -> int:
    """The cases the reading of a claim is trusted for. Needs no network."""
    def claim(body: str, title: str = "WIP: a change", changed: tuple[str, ...] = ()) -> dict:
        return claim_of({"number": 1, "title": title, "body": body,
                         "files": [{"path": path} for path in changed]})

    named = claim("Task: a row\nFiles: `src/a.cpp`\nPhase 5, finding 7\nAgent: Heron\n\ntext")
    named_with_remark = claim("Task: a row\nFiles: `src/a.cpp`\nPhase 5, finding 7\nAgent: Heron, since 22 November.\n")
    numbered = claim("Task: a row\nFiles: `src/a.cpp` (new), `include/a.hpp`,\n`tests/test_suite.cpp`\nPhase 5, finding 7\nAgent: Heron\n\ntext, `not/a/file.cpp`")
    plain = claim("Task: not a row of the table.\nFiles: `ROADMAP.md`\nNo phase, no finding: documents only; no C++ changed.\n\ntext")
    other = claim("Task: something else.\nFiles: `docs/README.md`\nNo phase, no finding: tooling, nothing that moves a scoreboard.\n")
    sentence = claim("Task: a row\nFiles: `src/a.cpp`, `.github/workflows/ci.yml`, `docs/findings/64-lists.md`.\nPhase 5, finding 7\n")
    silent = claim("## What\n\nA change, described.", title="Phase 56: a title that says a number")
    folder = claim("Task: a row\nFiles: `tests/dom-conformance/`\nPhase 5, finding 7\n")
    inside = claim("Task: a row\nFiles: `src/b.cpp`\nPhase 6, finding 8\n", changed=("tests/dom-conformance/everyday.dat",))
    remark = claim("Task: a row\nFiles: `src/a.cpp` (the `f()` helper), `tests/test_suite.cpp`\nPhase 5, finding 7\n")
    around = claim("Task: a row\nFiles: new `src/a.cpp`, `src/b.cpp` -- the helper; `src/c.cpp` (half (the `g()` half, not `h()`))\nPhase 5, finding 7\n")
    unpaired = claim("Task: a row\nFiles: `src/a.cpp` (new, `src/b.cpp`\nPhase 5, finding 7\n")

    # `staleness` asks git, and this self-test needs no network. What is pinned
    # here is what a claim says about each of the three answers it can give,
    # which is the thing the session that opened a 39-commit-old landing never saw.
    stale = [(0, ""), (39, "it does not merge with main any more (tests/test_suite.cpp)"),
             (39, ""), (-1, "this clone does not have the commit abc1234")]
    wanted_stale = [
        [(False, "main is in the head commit abc1234")],
        [(True, "it does not merge with main any more (tests/test_suite.cpp): it is 39 commit(s) "
                "behind main. Merge main in, or close it if what it was for has landed")],
        [(False, "39 commit(s) behind main, and it still merges")],
        [(True, "this clone does not have the commit abc1234")],
    ]

    cases = [
        ("the three lines: the numbers", (numbered["phase"], numbered["finding"]), (5, 7)),
        ("the three lines: the files, over two lines, without what is in brackets",
         numbered["files"], {"src/a.cpp", "include/a.hpp", "tests/test_suite.cpp"}),
        ("a remark in brackets that has brackets in it is a remark to its end",
         remark["files"], {"src/a.cpp", "tests/test_suite.cpp"}),
        ("a name in backticks is the name, whatever is said around it, and a semicolon parts two as a comma does",
         around["files"], {"src/a.cpp", "src/b.cpp", "src/c.cpp"}),
        ("brackets that do not pair up are read as they were", unpaired["files"], {"src/a.cpp", "src/b.cpp"}),
        ("the three lines are a claim", numbered["has_claim_lines"], True),
        ("`No phase, no finding` is the third line of a claim, and a claim", plain["has_claim_lines"], True),
        ("`No phase, no finding` takes no number", (plain["phase"], plain["finding"]), (None, None)),
        ("`No phase, no finding` ends the list of files: its words are not files", plain["files"], {"ROADMAP.md"}),
        ("two pull requests without numbers share no file", same_files(plain["files"], other["files"]), []),
        ("a name at the end of a sentence loses the full stop, one that begins with a full stop keeps it",
         sentence["files"], {"src/a.cpp", ".github/workflows/ci.yml", "docs/findings/64-lists.md"}),
        ("no claim lines is no claim", silent["has_claim_lines"], False),
        ("no claim lines: the number in the title is still a number in use", silent["phase"], 56),
        ("a name that ends in / is every file under it",
         same_files(folder["files"], inside["files"]), ["tests/dom-conformance/everyday.dat"]),
        ("the files every pull request changes are shared by none",
         same_files({"AGENTS.md", "README.md"}, {"AGENTS.md", "README.md"}), []),
        ("a directory every pull request adds its own file to, named bare, claims nobody's file in it",
         same_files({"src/js/JsOps.cpp", "tests/suites/", "docs/phases/", "docs/findings"},
                    {"tests/suites/393-json-raw-json.cpp", "docs/phases/393-a-number.md", "docs/findings/393-the-text.md"}), []),
        ("a file added there under another number than its own is a refusal",
         [text for blocking, text in claim_problems(
             dict(claim("Task: a row\nFiles: `docs/phases/387-a-number.md`, `docs/findings/393-the-text.md`, `tests/suites/1-old.cpp`\n"
                        "Phase and finding: this pull request's number\nAgent: Merlin\n"), number=393, phase=393, finding=393),
             [], Main({1}, {1}, {1}, {1}, 1, 1), lambda name: name == "tests/suites/1-old.cpp") if blocking],
         ["`docs/phases/387-a-number.md` is called by 387, and this pull request's number is 393: rename it (`docs/phases/393-...`)"]),
        ("...and the file of the task it takes is main's to keep its name, though no phase of that number is written (#728)",
         [text for blocking, text in claim_problems(
             dict(claim("Task: a row\nFiles: src/js/JsEval.cpp, docs/tasks/705-a-js-call-level-costs-4-kb-of-native-stack.md, "
                        "tests/suites/728-a-js-call-reaches-node-depth.cpp\n"
                        "Phase and finding: this pull request's number\nAgent: Merlin\n"), number=728, phase=728, finding=728),
             [], Main({1}, {1}, {1}, {1}, 1, 1),
             lambda name: name in ("src/js/JsEval.cpp", "docs/tasks/705-a-js-call-level-costs-4-kb-of-native-stack.md")) if blocking],
         []),
        ("...and a file main has not is refused, though a phase of that number is written (#694)",
         [text for blocking, text in claim_problems(
             dict(claim("Task: a row\nFiles: src/net/Fetch.cpp, tests/suites/688-fetch-network-error-is-a-type-error.cpp\n"
                        "Phase and finding: this pull request's number\nAgent: Merlin\n"), number=694, phase=694, finding=694),
             [], Main({688}, {688}, {688}, {688}, 688, 688), lambda name: name == "src/net/Fetch.cpp") if blocking],
         ["`tests/suites/688-fetch-network-error-is-a-type-error.cpp` is called by 688, and this pull request's number is 694: "
          "rename it (`tests/suites/694-...`)"]),
        ("...and a pattern names no one file: it goes by the number",
         [text for blocking, text in claim_problems(
             dict(claim("Task: a row\nFiles: tests/suites/565-*.cpp, tests/suites/566-*.cpp\n"
                        "Phase and finding: this pull request's number\nAgent: Merlin\n"), number=900, phase=900, finding=900),
             [], Main({565}, {565}, {565}, {565}, 565, 565), lambda name: False) if blocking],
         ["`tests/suites/566-*.cpp` is called by 566, and this pull request's number is 900: rename it (`tests/suites/900-...`)"]),
        ("a claim with no push and no word from its agent for two hours is called quiet",
         (quiet_note("WIP: a row", 0, 21.3, "Rowan", False) or "")[:112],
         "QUIET: no push for 21.3 h (nothing in it but its claim), and no comment in Rowan's name anywhere in the last 2 h"),
        ("...and it says who may close it: the agent the person has given its task to, a retired agent's successor (#367)",
         [(quiet_note("WIP: a row", changed, 21.3, "Rowan", False) or "").split("(Only when ")[-1] for changed in (0, 3)],
         ["the person has told you that its agent is retired and its task is yours: say so on it, and close it. "
          "AGENTS.md, \"Before starting\", point 1)",
          "the person has told you that its agent is retired and its task is yours: say so on it, take its commits, and close it. "
          "AGENTS.md, \"Before starting\", point 1)"]),
        ("...and one that has been asked about is not asked about again: the comments of others since its last push and "
         "its agent's last word on it are counted, and the note says to tell the person, not to ask",
         [asked_already(comments, "Rowan", "2026-11-28T04:36:00Z") for comments in (
             [{"body": "Cedar: are you still working on it?", "created_at": "2026-11-28T07:45:00Z"},
              {"body": "Lander: #7 is a draft now", "created_at": "2026-11-28T09:03:00Z"},
              {"body": "Ternik: checking in", "created_at": "2026-11-28T14:17:00Z"}],
             [{"body": "Cedar: are you still working on it?", "created_at": "2026-11-28T07:45:00Z"},
              {"body": "Rowan: yes, the gate is running", "created_at": "2026-11-28T07:50:00Z"}],
             [{"body": "Cedar: a word before the push", "created_at": "2026-11-28T04:00:00Z"}],
             [{"body": "Cedar: are you?", "created_at": "2026-11-28T07:45:00Z"}, {"body": "Rowan: yes", "created_at": "2026-11-28T07:50:00Z"},
              {"body": "(no name) and still?", "created_at": "2026-11-28T12:00:00Z"}],
             [])]
         + [("ask in a comment on it" in (quiet_note("WIP: a row", 0, 21.3, "Rowan", False, asked) or ""),
             "do not ask again" in (quiet_note("WIP: a row", 0, 21.3, "Rowan", False, asked) or ""),
             (quiet_note("WIP: a row", 0, 21.3, "Rowan", False, asked) or "").count("(Only when the person has told you"))
            for asked in (None, (2, "Ternik", "2026-11-28T14:17:00Z"))]
         + ["It is still a claim, and not yours to take or to close. It has been written to since its last push (1 comment, the last by Vega "
            in (quiet_note("WIP: a row", 3, 21.3, "Rowan", False, (1, "Vega", "2026-11-28T14:17:00Z")) or "")],
         [(3, "Ternik", "2026-11-28T14:17:00Z"), None, None, (1, "somebody", "2026-11-28T12:00:00Z"), None,
          (True, False, 1), (False, True, 1), True]),
        ("...not one whose agent wrote somewhere in that time: #389, which was closed for its silence and was not silent",
         quiet_note("WIP: a row", 0, 2.6, "Vireo", True), None),
        ("...not one pushed to an hour ago, and not one that is finished and waits to land",
         (quiet_note("WIP: a row", 0, 1.9, "Vireo", False), quiet_note("Phase 5: a row", 4, 30.0, "Vireo", False)),
         (None, None)),
        ("...one with files in it is work in progress, and one that names no agent says so",
         (quiet_note("WIP: a row", 3, 5.0, None, False) or "")[:103],
         "QUIET: no push for 5.0 h (work in progress), and it names no agent whose comments could be looked for i"),
        ("...and one that has its phase, its finding and its suite, and a passed run on its head, looks whole (#646, #649)",
         [looks_whole(649, files, state) for files, state in (
             (["docs/findings/649-a.md", "docs/phases/649-b.md", "src/js/A.cpp", "tests/suites/649-c.cpp"], "short"),
             (["docs/findings/649-a.md", "docs/phases/649-b.md", "src/js/A.cpp", "tests/suites/649-c.cpp"], "passed"),
             (["docs/findings/649-a.md", "docs/phases/649-b.md", "src/js/A.cpp", "tests/suites/649-c.cpp"], "failed"),
             (["docs/findings/649-a.md", "docs/phases/649-b.md", "src/js/A.cpp", "tests/suites/649-c.cpp"], "none"),
             (["src/js/A.cpp", "tests/suites/649-c.cpp"], "short"),
             (["docs/findings/646-a.md", "docs/phases/646-b.md", "tests/suites/646-c.cpp"], "short"))],
         [True, True, False, False, False, False]),
        ("...which the note says in place of `work in progress`, with what to tell the person",
         [(quiet_note("WIP: a row", 3, 52.0, "Wexel", False, None, whole) or "")[:140] for whole in (True, False)]
         + ["a Continue in that chat may land it" in (quiet_note("WIP: a row", 3, 52.0, "Wexel", False, None, True) or ""),
            "LOOKS WHOLE" in (quiet_note("WIP: a row", 0, 52.0, "Wexel", False, None, True) or "")],
         ["QUIET: no push for 52.0 h (IT LOOKS WHOLE), and no comment in Wexel's name anywhere in the last 2 h. Its phase, its finding and its suite ar",
          "QUIET: no push for 52.0 h (work in progress), and no comment in Wexel's name anywhere in the last 2 h. It is still a claim, and not yours to",
          True, False]),
        ("whose a comment is, is its first word, and the newest of each name is kept",
         last_words([
             {"body": "Vireo: The #389 claim check reports overlap", "created_at": "2026-11-25T05:02:57Z",
              "issue_url": "https://api.github.com/repos/o/r/issues/416"},
             {"body": "**Merlin — claim: PR #414", "created_at": "2026-11-25T05:00:02Z",
              "issue_url": "https://api.github.com/repos/o/r/issues/219"},
             {"body": "Vireo: claiming the row", "created_at": "2026-11-25T02:40:00Z",
              "issue_url": "https://api.github.com/repos/o/r/issues/389"},
             {"body": "", "created_at": "2026-11-25T05:10:00Z", "issue_url": "https://api.github.com/repos/o/r/issues/1"},
         ]),
         {"Vireo": ("2026-11-25T05:02:57Z", 416), "Merlin": ("2026-11-25T05:00:02Z", 219)}),
        ("a file main has, which an earlier pull request changes too, is a note and no refusal",
         [(blocking, text[:60]) for blocking, text in claim_problems(
             dict(claim("Task: a row\nFiles: `src/js/JsInterpreter.cpp`, `tools/new.py`\nPhase and finding: this pull request's number\nAgent: Vega\n"), number=390, phase=390, finding=390),
             [dict(claim("Task: another\nFiles: `src/js/JsInterpreter.cpp`, `tools/new.py`\nPhase and finding: this pull request's number\nAgent: Cedar\n"), number=387, phase=387, finding=387)],
             Main({1}, {1}, {1}, {1}, 1, 1), on_main_file=lambda name: name.startswith("src/"))],
         [(True, "#387 had tools/new.py first, and `main` has no such file: tw"),
          (False, "#387, opened first, changes src/js/JsInterpreter.cpp too. It")]),
        ("the file of the task it takes, named by a pattern that fits a file of main, is its own to change",
         claim_problems(
             dict(claim("Task: a row\nFiles: `src/a.cpp`, `docs/tasks/861-*.md`, `docs/tasks/876-*.md`\nPhase and finding: this pull request's number\nAgent: Vega\n"),
                  number=876, phase=876, finding=876),
             [], Main({1}, {1}, {1}, {1}, 1, 1), on_main_file=lambda name: name in ("src/a.cpp", "docs/tasks/861-*.md")), []),
        ("...and a pattern under another number that fits nothing on main is still to be renamed",
         [text[:58] for blocking, text in claim_problems(
             dict(claim("Task: a row\nFiles: `src/a.cpp`, `docs/tasks/861-*.md`\nPhase and finding: this pull request's number\nAgent: Vega\n"),
                  number=876, phase=876, finding=876),
             [], Main({1}, {1}, {1}, {1}, 1, 1), on_main_file=lambda name: name == "src/a.cpp")],
         ["`docs/tasks/861-*.md` is called by 861, and this pull requ"]),
        ("...nor do two pull requests that both name it bare share it",
         same_files({"docs/phases/", "docs/findings/"}, {"docs/phases/", "docs/findings/"}), []),
        ("...a file in it that two name is still shared",
         same_files({"tests/suites/393-json-raw-json.cpp"}, {"tests/suites/393-json-raw-json.cpp", "tests/suites/"}),
         ["tests/suites/393-json-raw-json.cpp"]),
        ("a file named before its number is known is nobody's: two that both say N share nothing",
         same_files({"tests/suites/N-*.cpp", "docs/phases/N-*.md", "docs/findings/N-*.md", "src/js/VM.cpp"},
                    {"docs/findings/N-*.md", "docs/phases/N-*.md", "tests/suites/N-*.cpp", "src/js/JsOps.cpp"}), []),
        ("...however the number that is not there yet is written",
         [name for name in ("docs/phases/N-….md", "docs/phases/NNN-a-name.md", "tests/suites/<N>-a-name.cpp",
                            "tests/suites/*.cpp", "docs/findings/{N}-x.md", "docs/findings/#-x.md", "tests/suites/...",
                            "docs/phases/PR-x.md", "tests/suites/[N]-x.cpp")
          if not claims_nothing(name)], []),
        ("...a file there with a number, or with a name of its own, is a file",
         [name for name in ("docs/phases/419-*.md", "tests/suites/421-the-vm-binds.cpp", "tests/suites/README.md",
                            "tests/suites/Nesting.hpp", "docs/findings/names.md", "src/N-*.cpp", "tools/N-x.py")
          if claims_nothing(name)], []),
        ("...and the later of two that wrote N is refused nothing and told nothing for it",
         claim_problems(
             dict(claim("Task: a row\nFiles: src/js/VM.cpp, tests/suites/N-*.cpp, docs/phases/N-*.md, docs/findings/N-*.md\n"
                        "Phase and finding: this pull request's number\nAgent: Arena\n"), number=421, phase=421, finding=421),
             [dict(claim("Task: another\nFiles: `src/js/JsOps.cpp`, `tests/suites/N-*.cpp`, `docs/phases/N-*.md`, `docs/findings/N-*.md`\n"
                         "Phase and finding: this pull request's number\nAgent: Marten\n"), number=415, phase=415, finding=415)],
             Main({1}, {1}, {1}, {1}, 1, 1), on_main_file=lambda name: name.startswith("src/")), []),
        ("...and the pull request that names it bare is told so, in a note",
         [text[:74] for blocking, text in claim_problems(
             claim("Task: a row\nFiles: `src/a.cpp`, `docs/phases/`\nPhase and finding: this pull request's number\nAgent: Vega\n"),
             [], Main({1}, {1}, {1}, {1}, 1, 1)) if not blocking and "Files:" in text],
         ["its `Files:` line names `docs/phases/`: every pull request adds a file of "]),
        ("a claim without numbers is called that, not `Phase None`", numbers_of(plain), "no phase, no finding"),
        ("`Agent: Heron` is the agent's name", named["agent"], "Heron"),
        ("a name ends at the first space or stop", named_with_remark["agent"], "Heron"),
        ("the line `next_ids.py --pr-body` prints is not a name until it is written over",
         claim("Task: a row\nFiles: `src/a.cpp`\nPhase 5, finding 7\nAgent: <the name you gave yourself>\n")["agent"], None),
        ("no `Agent:` line is no name, and still a claim", (plain["agent"], plain["has_claim_lines"]), (None, True)),
        ("...and what `claim N` says about it is a note, which stops nothing",
         claim_problems(plain, [plain], Main({1}, {1}, {1}, {1}, 1, 1)),
         [(False, 'no `Agent:` line: give yourself a name and put it under the three lines (AGENTS.md, "Working together")')]),
        ("the third line with the number written out is the claim line when the number is the pull request's own",
         [(c["has_claim_lines"], c["phase"], c["finding"], sorted(c["files"])) for c in (
             claim_of({"number": 633, "title": "WIP: a change", "files": [],
                       "body": "Task: a row\nFiles: `src/a.cpp`\nPhase and finding: 633 (this pull request's number)\nAgent: Tern\n"}),)],
         [(True, 633, 633, ["src/a.cpp"])]),
        ("...and when it says `this pull request` and no more (#517)",
         [(c["has_claim_lines"], c["phase"], c["lacks"]) for c in (
             claim_of({"number": 517, "title": "WIP: a change", "files": [],
                       "body": "Task: a row\n\nWords.\n\nFiles: `src/a.cpp`\nPhase and finding: this pull request\nAgent: Siskin\n"}),
             claim_of({"number": 517, "title": "WIP: a change", "files": [],
                       "body": "Task: a row\nFiles: `src/a.cpp`\nPhase and finding: this pull request is the third\n"}))],
         [(True, 517, []), (False, None, ["`Phase and finding: 517`"])]),
        ("a text that is no claim is told which of the three lines it has not",
         [lacking(claim_of({"number": 517, "title": "WIP: a change", "files": [], "body": body})) for body in (
             "Task: a row\nFiles: `src/a.cpp`\nPhase and finding: 517\n", "Task: a row\nPhase and finding: the next one\n", "Words.\n")],
         ["", ": among its first 16 lines there is no line `Files:` and none `Phase and finding: 517`. "
              "`python3 tools/ci/ghpost.py body 517 FILE` mends it, with no push. Run `python3 tools/ci/ghsanity.py --check FILE` on that file before posting it: a body carrying a backslash before a letter u has twice made GitHub answer a read of the very pull request or board thread that carried it with JSON no client can parse, which is #1670 seen from the writing side (29 December 2026).",
          ": among its first 16 lines there is no line `Task:` and none `Files:` and none `Phase and finding: 517`. "
          "`python3 tools/ci/ghpost.py body 517 FILE` mends it, with no push. Run `python3 tools/ci/ghsanity.py --check FILE` on that file before posting it: a body carrying a backslash before a letter u has twice made GitHub answer a read of the very pull request or board thread that carried it with JSON no client can parse, which is #1670 seen from the writing side (29 December 2026)."]),
        ("the third line is read by its first words: `Phase and finding: Phase 686, finding 686` is #686's claim (3 December), "
         "and ends the list of its files; another number in it is no claim, on #686 or on another",
         [(c["has_claim_lines"], c["phase"], c["finding"], sorted(c["files"])) for c in (
             claim_of({"number": number, "title": "WIP: a change", "files": [],
                       "body": f"Task: a row\nFiles: `src/a.cpp`,\n`src/b.cpp`\n{third}\nAgent: Virel\n"})
             for number, third in ((686, "Phase and finding: Phase 686, finding 686"), (686, "Phase and finding: Phase 686, finding 687"),
                                   (687, "Phase and finding: Phase 686, finding 686"), (686, "Phase and finding: #686."),
                                   (686, "Phase and finding: the next free pair")))],
         [(True, 686, 686, ["src/a.cpp", "src/b.cpp"]), (False, None, None, ["src/a.cpp", "src/b.cpp"]),
          (False, None, None, ["src/a.cpp", "src/b.cpp"]), (True, 686, 686, ["src/a.cpp", "src/b.cpp"]),
          (False, None, None, ["src/a.cpp", "src/b.cpp"])]),
        ("a file added where every pull request adds its own is called by a number (#673)",
         unnumbered(673, ["docs/tasks/form-submission.md", "docs/tasks/673-form-submission.md",
                          "docs/phases/673-form-submission-navigation.md", "tests/suites/helpers/x.cpp", "tests/suites/form.cpp"]),
         ["`docs/tasks/form-submission.md` is added and is not called by this pull request's number: a file added there is "
          "`docs/tasks/673-a-few-words.md`, and the landing session takes no pull request that adds another (`git mv "
          "docs/tasks/form-submission.md docs/tasks/673-form-submission.md`, and the same name wherever it is written)",
          "`tests/suites/helpers/x.cpp` is added and is not called by this pull request's number: a file added there is "
          "`tests/suites/673-a-few-words.cpp`, and the landing session takes no pull request that adds another",
          "`tests/suites/form.cpp` is added and is not called by this pull request's number: a file added there is "
          "`tests/suites/673-a-few-words.cpp`, and the landing session takes no pull request that adds another (`git mv "
          "tests/suites/form.cpp tests/suites/673-form.cpp`, and the same name wherever it is written)"]),
        ("...and by its own number, whether or not main has a phase of the other (#694)",
         unnumbered(694, ["tests/suites/688-fetch-network-error-is-a-type-error.cpp", "tests/suites/694-x.cpp",
                          "docs/findings/6940-x.md", "src/net/688-x.cpp"]),
         ["`tests/suites/688-fetch-network-error-is-a-type-error.cpp` is added and is called by 688, which is not this pull "
          "request's number: a file added there is `tests/suites/694-...`, and the landing session takes no pull request "
          "that adds another (`git mv tests/suites/688-fetch-network-error-is-a-type-error.cpp "
          "tests/suites/694-fetch-network-error-is-a-type-error.cpp`, and the same wherever the name or that number is "
          "written for this file: its first line, the `Files:` line of the pull request)",
          "`docs/findings/6940-x.md` is added and is called by 6940, which is not this pull request's number: a file added "
          "there is `docs/findings/694-...`, and the landing session takes no pull request that adds another (`git mv "
          "docs/findings/6940-x.md docs/findings/694-x.md`, and the same wherever the name or that number is written for "
          "this file: its first line, the `Files:` line of the pull request)"]),
        ("...which `claim N` says once of a file that its `Files:` line names under a number main does not have",
         not_said_twice(["`docs/phases/387-a-number.md` is called by 387, and this pull request's number is 393: rename it "
                         "(`docs/phases/393-...`)", "`src/a.cpp` is in #12 as well"],
                        ["`docs/phases/387-a-number.md` is added and is called by 387, which is not this pull request's number: x",
                         "`tests/suites/387-a-number.cpp` is added and is called by 387, which is not this pull request's number: x",
                         "`src/a.cpp` is added and is called by nothing"]),
         ["`tests/suites/387-a-number.cpp` is added and is called by 387, which is not this pull request's number: x",
          "`src/a.cpp` is added and is called by nothing"]),
        ("...and that its line ends are written out as two characters, when they are (#673)",
         [lacking(claim_of({"number": 673, "title": "WIP: Form submission", "files": [], "body": body})) for body in (
             "Task: Form submission\\nFiles: src/js/DomFormBindings.cpp, AGENTS.md\\nPhase and finding: this pull request's number\\n\\nAgent: test",
             "Task: a row\nFiles: `src/a.cpp`\nPhase and finding: this pull request's number\nAgent: Heron\n\nThe shell leaves a \\n as it is.\n")],
         [": its line ends are written out as the two characters `\\n`, a backslash and an n, so the whole claim is one line "
          "and is not read (`gh pr create --body \"...\"` leaves them as they are). Write the lines into a file, a line each, "
          "and `python3 tools/ci/ghpost.py body 673 FILE` mends it, with no push", ""]),
        ("...and no claim line when it is another number",
         claim_of({"number": 632, "title": "WIP: a change", "files": [],
                   "body": "Task: a row\nFiles: `src/a.cpp`\nPhase and finding: 628\nAgent: Heron\n"})["has_claim_lines"], False),
        ("the board and a watch are not claims",
         [bool(NOT_A_CLAIM_RE.match(t)) for t in ("BOARD: hand-overs", "WATCH: 22 November", "WIP: a board", "Board games")],
         [True, True, False, False]),
        ("what a tool installed is not committed: the pull request has to change",
         [(blocking, text[:76]) for blocking, text in claim_problems(
             claim("Task: a row\nFiles: `src/a.cpp`\nPhase and finding: this pull request's number\nAgent: Heron\n",
                   changed=("src/a.cpp", "node_modules/jsdom/package.json", "node_modules/xmlchars/xmlchars.js")),
             [], Main({1}, {1}, {1}, {1}, 1, 1))][:1],
         [(True, "it commits what a tool installed: `node_modules/` (`node_modules/jsdom/packa")]),
        ("...wherever it is, and a file that only has such a word in its name is not that",
         [bool(INSTALLED_RE.match(name)) for name in ("tools/x/node_modules/a.js", "tools/__pycache__/a.pyc", "docs/node_modules.md",
                                                      "src/venv.cpp", "build/jsdom/node_modules/a.js")],
         [True, True, False, False, True]),
        ("the board is never merged; a watch is, by the landing session, at its end",
         [bool(NEVER_MERGED_RE.match(t)) for t in ("BOARD: hand-overs", "WATCH: 22 November", "Land #140")],
         [True, False, False]),
        ("a claim with numbers is called by them", numbers_of(numbered), "Phase 5, finding 7"),
    ]

    # main has write-ups of phases 1-4 and 6 and of findings 1-6 and 8, and
    # floors of 6 and 8: Phase 5 and finding 7 are taken and have no write-up.
    main = Main(set(range(1, 7)), set(range(1, 9)), {1, 2, 3, 4, 6}, {1, 2, 3, 4, 5, 6, 8}, 6, 8)
    below = claim_problems(numbered, [numbered], main)
    written = claim_problems(claim("Task: a row\nFiles: `src/c.cpp`\nPhase 6, finding 8\nAgent: Heron\n"), [], main)
    free = claim_problems(claim("Task: a row\nFiles: `src/c.cpp`\nPhase 7, finding 9\nAgent: Heron\n"), [], main)
    cases += [
        ("a number at or below a floor that has no write-up does not stop its pull request",
         [blocking for blocking, _text in below], [False, False]),
        ("and the remark says where it stands",
         ["has no write-up on main" in text and "floor" in text for _blocking, text in below], [True, True]),
        ("a number that has a write-up on main stops it",
         written, [(True, "Phase 6 is on main already"), (True, "finding 8 is on main already")]),
        ("a number above the floors that has no write-up is free", free, []),
    ]
    # What the landing session asks before it takes a pull request: who has a
    # number to change. #1 said Phase 9 first, #2 says it too and finding 11
    # alone, #3 says a phase that has a write-up on main.
    first = dict(claim("Task: a row\nFiles: `src/c.cpp`\nPhase 9, finding 10\nAgent: Heron\n"), number=1)
    second = dict(claim("Task: a row\nFiles: `src/d.cpp`\nPhase 9, finding 11\nAgent: Marten\n"), number=2)
    third = dict(claim("Task: a row\nFiles: `src/e.cpp`\nPhase 6, finding 12\nAgent: Kestrel\n"), number=3)
    own = claim_of({"number": 360, "title": "WIP: a change", "files": [],
                    "body": "Task: a row\nFiles: `src/f.cpp`,\n`src/g.cpp`\nPhase and finding: this pull request's number\nAgent: Heron\n\ntext"})
    own_too = claim_of({"number": 361, "title": "WIP: another", "files": [],
                        "body": "Task: a row\nFiles: `src/h.cpp`\nPhase and finding: this pull request's number\nAgent: Marten\n"})
    cases += [
        ("a claim whose numbers are the pull request's own number",
         (own["phase"], own["finding"], own["has_claim_lines"], sorted(own["files"]), own["agent"]),
         (360, 360, True, ["src/f.cpp", "src/g.cpp"], "Heron")),
        ("it is called by them", numbers_of(own), "Phase 360, finding 360"),
        ("two such claims have nothing to change, whenever they were opened", number_clashes([own, own_too], main), []),
        ("and nothing is wrong with one", [text for blocking, text in claim_problems(own, [own, own_too], main) if blocking], []),
        ("the line is read whatever its capitals, and with `the` for `this`",
         [bool(OWN_NUMBER_RE.match(line)) for line in ("Phase and finding: this pull request's number",
                                                       "phase and finding: the pull request's number (360)",
                                                       "Phase and finding: this pull request's own number",
                                                       "Phase 5, finding 7", "Phase and finding: 360")],
         [True, True, True, False, False]),
    ]
    cases += [
        ("the later of two that say one phase has a number to change, and so has one whose phase is on main; the first has not",
         number_clashes([first, second, third], main),
         [(2, "Phase 9: #1 had it first. This one moves"), (3, "Phase 6 is on main already")]),
        ("files that two pull requests share are not a number to change",
         number_clashes([dict(first, number=4), dict(claim("Task: a row\nFiles: `src/c.cpp`\nPhase 13, finding 14\n"), number=5)], main), []),
    ]
    # When a merge needs no new CI run: what is a document, what is a check
    # that reads documents, and what the two sides of a merge may have changed.
    def kinds(name: str) -> tuple[bool, bool]:
        return bool(DOCUMENT.search(name)), bool(QUICK.search(name))

    def verdict(**found) -> tuple[list[bool], bool]:
        facts = dict(head="a" * 40, behind=0, main_files=[], pr_files=["src/a.cpp", "README.md"],
                     head_state="passed", head_bad=[], ran_on="a" * 40, ran_state="passed", since=[])
        facts.update(found)
        watch_on = facts.pop("watch_on", False)
        lines, quick = ci_verdict(Evidence(**facts), watch_on)
        return [ok for ok, _text in lines], quick

    moved = dict(behind=2)
    no_run = dict(head_state="none", ran_on="b" * 40)
    cases += [
        ("documents: at the top of the tree, under docs/, the README.md of a test directory",
         [kinds(n) for n in ("README.md", "AGENTS.md", "docs/phases/63-a.md", "docs/state.json", "tests/wpt/README.md")],
         [(True, True)] * 5),
        ("the checks that read documents are quick and are not documents",
         [kinds(n) for n in ("tools/ci/check_docs.py", "tools/ci/check_numbers.py", "tools/next_ids.py")],
         [(False, True)] * 3),
        ("neither: a file run_wpt.py would not find in its manifest, another tool, the build, the workflow, a test",
         [kinds(n) for n in ("tests/wpt/dom/nodes/notes.md", "src/notes.md", "tools/conformance/run_wpt.py",
                             "Makefile", ".github/workflows/ci.yml", "tests/test_suite.cpp")],
         [(False, False)] * 6),
        ("CI passed on a head that has main in it: ready, and nothing more to run",
         verdict(), ([True, True], False)),
        ("main moved by a line of README.md: no new CI run, the quick checks decide",
         verdict(**moved, main_files=["README.md"]), ([True, True], True)),
        ("main moved by documents and a check that reads them: the same",
         verdict(**moved, main_files=["README.md", "ROADMAP.md", "tools/ci/check_numbers.py"]), ([True, True], True)),
        ("main moved by those and by the Makefile and the workflow (#92, which #91 was merged without): a new run",
         verdict(**moved, main_files=[".github/workflows/ci.yml", "Makefile", "README.md", "tools/ci/check_numbers.py"]),
         ([False, True], False)),
        ("main moved by engine code: a new run",
         verdict(**moved, main_files=["src/js/JsEval.cpp"]), ([False, True], False)),
        ("main moved by more files than GitHub lists: a new run",
         verdict(**moved, main_files=None), ([False, True], False)),
        ("a pull request of documents only needs no CI run of its own, wherever main is (#93, #95)",
         verdict(**moved, main_files=["src/js/JsEval.cpp"], pr_files=["README.md"], head_state="none", ran_on=None),
         ([True, True], True)),
        ("...nor has it to wait for the one that is running",
         verdict(pr_files=["README.md"], head_state="running", head_bad=["Build: in_progress"]), ([True, True], True)),
        ("...but a run that failed on its head stops it",
         verdict(pr_files=["README.md"], head_state="failed", head_bad=["Documentation shape: failure"]),
         ([True, False], False)),
        ("a pull request that changes a check needs CI on its head once, and no second run when engine code lands",
         verdict(**moved, main_files=["src/js/JsEval.cpp"], pr_files=["AGENTS.md", "tools/ci/check_pr.py"]),
         ([True, True], True)),
        ("...the once is not waived",
         verdict(**moved, main_files=["src/js/JsEval.cpp"], pr_files=["AGENTS.md", "tools/ci/check_pr.py"],
                 head_state="none", ran_on=None), ([True, False], False)),
        ("a head pushed with [skip ci] after a run that passed, documents changed since: the quick checks decide",
         verdict(**no_run, since=["AGENTS.md"]), ([True, True], True)),
        ("...a check changed since: a new run",
         verdict(**no_run, since=["AGENTS.md", "tools/ci/check_pr.py"]), ([True, False], False)),
        ("...the run before it failed: not ready",
         verdict(**no_run, ran_state="failed", since=["AGENTS.md"]), ([True, False], False)),
        ("a pull request that changes a check, after merging main with [skip ci] to settle a conflict in a document: "
         "its own checks are as CI saw them",
         verdict(**no_run, pr_files=["AGENTS.md", "tools/ci/check_pr.py"],
                 since=["AGENTS.md", "src/js/JsEval.cpp", "tests/test_suite.cpp"]), ([True, True], True)),
        ("...but not when its checks changed since that run",
         verdict(**no_run, pr_files=["AGENTS.md", "tools/ci/check_pr.py"],
                 since=["AGENTS.md", "src/js/JsEval.cpp", "tools/ci/check_pr.py"]), ([True, False], False)),
        ("...and an engine change that merged main with [skip ci] needs its run",
         verdict(**no_run, since=["AGENTS.md", "src/js/JsEval.cpp"]), ([True, False], False)),
        ("CI still running on an engine change: not ready",
         verdict(head_state="running", head_bad=["Build: in_progress"]), ([True, False], False)),
        ("main moved by engine code the branch had already (a head it carries was merged first): "
         "merged, it is the tree CI passed on, and the quick checks decide",
         verdict(**moved, main_files=["src/js/JsEval.cpp", "tests/test_suite.cpp"], same_tree=True), ([True], True)),
        ("...the same when the head is a merge that changed no file, pushed with [skip ci] after the run",
         verdict(**moved, **no_run, main_files=["src/js/JsEval.cpp"], since=["src/js/JsEval.cpp"], same_tree=True),
         ([True], True)),
        ("...but a run that failed on the head is not outvoted by an older one on the same tree",
         verdict(**moved, main_files=["src/js/JsEval.cpp"], head_state="failed", head_bad=["Build: failure"],
                 same_tree=True), ([False, False], False)),
        ("...nor is a run that failed made good by the tree being the same",
         verdict(**moved, **no_run, ran_state="failed", main_files=["src/js/JsEval.cpp"], since=[], same_tree=True),
         ([False, False], False)),
    ]

    # The watch. What the board says, at a time: the last status comment decides.
    def at(stamp: str) -> datetime:
        return datetime.strptime(stamp, STAMP).replace(tzinfo=timezone.utc)

    def said(text: str) -> dict:
        return {"body": text, "url": "https://github.com/o/r/pull/9#issuecomment-1"}

    on = said("Lander: WATCH ON until 2026-11-23 12:00 UTC. Last look 2026-11-23 05:00 UTC.\n\n"
              + WATCH_ON_TEXT.format(quiet=QUIET_AFTER_MINUTES, name="Lander"))
    off = said("Lander: WATCH OFF since 2026-11-23 06:01 UTC. It landed #1 and #2.")
    back = said("Lander: #7 is yours again (head abc1234): it conflicts with main in `src/a.cpp`")
    board = [said("Heron: a question about #7"), on, back, said("Heron: thanks")]
    # Since 10 December 2026 `merge N` never ends with "ready" for an agent,
    # and `landed N` never with "merge it yourself": the four states of the
    # board, and what a finished pull request's agent is told in each.
    off_now = said("Lander: WATCH OFF since 2026-11-23 06:01 UTC. It landed #1 and #2.\n\n" + WATCH_OFF_TEXT)
    told = [last_lines(7, watch_state(lines, at(when)))
            for lines, when in ((board, "2026-11-23 05:10"), (board, "2026-11-23 05:31"),
                                (board, "2026-11-23 12:01"), ([off_now], "2026-11-23 07:00"),
                                ([said("Heron: hello")], "2026-11-23 07:00"))]
    cases += [
        ("a finished pull request is never called ready to its agent: a watch on, gone quiet, over, off, or no status",
         [text.startswith("do not merge: ") and "ready" not in text and "gh pr merge" not in text for text in told],
         [True] * 5),
        ("...while a watch is on it waits for the answer",
         ["check_pr.py landed 7" in text for text in told], [True, False, False, False, False]),
        ("...with none on it waits as it is for the next watch, and the agent ends its turn",
         [NOBODY_MERGES in text and "the next watch takes it as it is" in text and "end the turn" in text for text in told],
         [False, True, True, True, True]),
        ("...and is told which of the three it is: quiet, over, or none",
         [text[len("do not merge: "):][:29] for text in told[1:]],
         ["no watch is on: the board say", "no watch is on: the one Lande", "no watch is on, and nobody me", "no watch is on, and nobody me"]),
        ("the status comment of a watch that is off still reads as off, with the rule under it",
         (watch_state([off_now], at("2026-11-23 07:00")).state, watch_state([off_now], at("2026-11-23 07:00")).name,
          "nobody merges their own pull request" in WATCH_OFF_TEXT and "Only a landing session merges" in
          WATCH_ON_TEXT.format(quiet=QUIET_AFTER_MINUTES, name="Lander")),
         ("off", "Lander", True)),
        ("`landed N` with no watch on says the same, and not \"merge it yourself\"",
         ("yourself" in waits_for_a_watch(7, "no watch is on"), waits_for_a_watch(7, "no watch is on").startswith(
             "no watch is on, and nobody merges their own pull request since 10 December 2026")),
         (False, True)),
    ]
    cases += [
        ("a board without a status comment: no watch",
         watch_state([said("Heron: hello")], at("2026-11-23 05:10")).state, "none"),
        ("ON, looked at ten minutes ago: a watch is on, whatever was written after the status comment",
         watch_state(board, at("2026-11-23 05:10")).state, "on"),
        ("...and it says until when, and who looked last",
         watch_state(board, at("2026-11-23 05:10")).says(),
         "a watch is on until 12:00 UTC on 23 November (Lander last looked at 05:00)"),
        (f"a last look {QUIET_AFTER_MINUTES} minutes old is still a watch",
         watch_state(board, at("2026-11-23 05:30")).state, "on"),
        ("one minute more and the watch has gone quiet: nobody waits for a landing session that is not there",
         (watch_state(board, at("2026-11-23 05:31")).state, watch_state(board, at("2026-11-23 05:31")).on),
         ("quiet", False)),
        ("a watch whose time is up is over, however lately it looked",
         watch_state([said("Lander: WATCH ON until 2026-11-23 12:00 UTC. Last look 2026-11-23 11:59 UTC.")],
                     at("2026-11-23 12:00")).state, "over"),
        ("OFF after ON: no watch", watch_state(board + [off], at("2026-11-23 06:05")).state, "off"),
        ("a status written when its own end was past is nobody's watch: the one before it counts (17:06 and 17:12, 28 November)",
         [watch_state(board + [said("Lander: WATCH ON until 2026-11-23 05:00 UTC. Last look 2026-11-23 05:06 UTC.")],
                      at("2026-11-23 05:10")).state,
          watch_state([said("Lander: WATCH ON until 2026-11-23 05:00 UTC. Last look 2026-11-23 05:06 UTC.")],
                      at("2026-11-23 05:10")).state], ["on", "none"]),
        ("...and the landing session's next status is then written under it, not over its own above it: an older checkout reads the last line",
         [bool(stray_status(lines, watch_state(lines, at("2026-11-23 05:10")).comment))
          for lines in (board + [said("Lander: WATCH ON until 2026-11-23 05:00 UTC. Last look 2026-11-23 05:06 UTC.")],
                        board, board + [said("Heron: is a watch on?")], [said("Heron: hello")])],
         [True, False, False, False]),
        ("the board's last hundred comments say what all of it would: when they are all of it; when they hold a status and "
         "begin before the pull request asked about was opened, or none is asked about; not without a status, nor with only "
         "one that nobody's watch wrote, nor when they begin after the pull request was opened",
         [tail_answers(tail, whole, back_to, at("2026-11-23 05:10"))
          for tail, whole, back_to in (
              ([dict(said("Heron: hello"), createdAt="2026-11-23T04:00:00Z")], True, "2026-11-01T00:00:00Z"),
              ([dict(on, createdAt="2026-11-23T04:00:00Z"), dict(back, createdAt="2026-11-23T04:30:00Z")], False, "2026-11-23T04:10:00Z"),
              ([dict(on, createdAt="2026-11-23T04:00:00Z")], False, None),
              ([dict(said("Heron: hello"), createdAt="2026-11-23T04:00:00Z")], False, None),
              ([dict(said("Lander: WATCH ON until 2026-11-23 05:00 UTC. Last look 2026-11-23 05:06 UTC."),
                     createdAt="2026-11-23T04:00:00Z")], False, None),
              ([dict(on, createdAt="2026-11-23T04:00:00Z")], False, "2026-11-23T03:59:59Z"),
              ([dict(on, createdAt="2026-11-23T04:00:00Z")], False, ""),
              ([dict(on)], False, "2026-11-23T04:10:00Z"))],
         [True, True, True, False, False, False, False, False]),
        ("...and the board is asked back to the oldest pull request that is finished by its title and no draft: not to a claim, "
         "the board or a watch; all of it when one does not say when it was opened; of no pull request when none is finished",
         [asked_back_to(prs) for prs in (
             [{"title": "WIP: a", "createdAt": "2026-11-01T00:00:00Z"}, {"title": "b", "createdAt": "2026-11-22T00:00:00Z"},
              {"title": "c", "createdAt": "2026-11-21T00:00:00Z"}, {"title": "d", "isDraft": True, "createdAt": "2026-11-02T00:00:00Z"},
              {"title": "BOARD: hand-overs", "createdAt": "2026-11-03T00:00:00Z"}, {"title": "WATCH: 23 November", "createdAt": "2026-11-04T00:00:00Z"}],
             [{"title": "b", "createdAt": "2026-11-22T00:00:00Z"}, {"title": "c"}],
             [{"title": "WIP: a", "createdAt": "2026-11-01T00:00:00Z"}, {"title": "BOARD: hand-overs"}])],
         ["2026-11-21T00:00:00Z", "", None]),
        ("...nobody but the landing session's tool writes one, nor one whose end is not ahead",
         [(not_the_landing_session(environment, end, at("2026-11-23 05:10")) or "")[:22]
          for environment, end in (({}, at("2026-11-23 06:00")), ({"CHECK_PR_LANDING": "1"}, at("2026-11-23 05:00")),
                                   ({"CHECK_PR_LANDING": "1"}, at("2026-11-23 05:10")),
                                   ({"CHECK_PR_LANDING": "1"}, at("2026-11-23 06:00")), ({"CHECK_PR_LANDING": "1"}, None),
                                   ({}, None))],
         ["nothing was written. T", "nothing was written. -", "nothing was written. -", "", "", "nothing was written. T"]),
        ("ON after OFF: the later one counts", watch_state([off, on], at("2026-11-23 05:10")).state, "on"),
        ("a line that only talks about a watch is not the status comment",
         watch_state([said("Heron: is a WATCH ON until tomorrow?"), said("WATCH ON until 2026-11-23 12:00 UTC.")],
                     at("2026-11-23 05:10")).state, "none"),
        ("the name in the status comment is the landing session's",
         watch_state([said("Osprey: WATCH OFF since 2026-11-23 06:01 UTC.")], at("2026-11-23 07:00")).name, "Osprey"),
        ("two landing sessions, one status: a watch that is on is its own name's to write; "
         "one that is off, over or quiet is anybody's to follow",
         [(anothers_watch(watch_state(board, at("2026-11-23 05:10")), "Junco") or "")[:44],
          anothers_watch(watch_state(board, at("2026-11-23 05:10")), "Lander"),
          anothers_watch(watch_state(board, at("2026-11-23 05:40")), "Junco"),
          anothers_watch(watch_state(board, at("2026-11-23 13:00")), "Junco"),
          anothers_watch(watch_state([off], at("2026-11-23 07:00")), "Junco"),
          anothers_watch(watch_state([], at("2026-11-23 07:00")), "Junco")],
         ["nothing was written. Lander's watch is on un", None, None, None, None, None]),
        ("a look of the same watch rewrites its status comment; so does its end",
         [rewrites(watch_state(board, at("2026-11-23 05:10")), at("2026-11-23 12:00")),
          rewrites(watch_state(board, at("2026-11-23 05:10")), None),
          rewrites(watch_state(board, at("2026-11-23 13:00")), None)], [True, True, True]),
        ("a new watch (after an OFF, on an empty board, or after one nobody ended: its time is up, or nobody "
         "has looked for half an hour) gets a comment of its own",
         [rewrites(watch_state(board + [off], at("2026-11-23 07:00")), at("2026-11-23 12:00")),
          rewrites(watch_state([], at("2026-11-23 07:00")), at("2026-11-23 12:00")),
          rewrites(watch_state(board + [off], at("2026-11-23 07:00")), None),
          rewrites(watch_state(board, at("2026-11-23 13:00")), at("2026-11-23 20:00")),
          rewrites(watch_state(board, at("2026-11-23 05:40")), at("2026-11-23 20:00"))], [False] * 5),
        ("a watch that is on and is given another end has moved its hour: its comment is rewritten, and no "
         "second one says ON above it (5 December)",
         [watch_state(board, at("2026-11-23 05:10")).state,
          rewrites(watch_state(board, at("2026-11-23 05:10")), at("2026-11-23 20:00"))], ["on", True]),
        ("sent back: at which head, and the whole of what was written",
         sent_back(board, 7), ("abc1234", "Lander: #7 is yours again (head abc1234): it conflicts with main in `src/a.cpp`")),
        ("sent back: not a pull request the board says nothing of", sent_back(board, 8), None),
        ("sent back twice: the last one counts",
         sent_back(board + [said("Lander: #7 is yours again (head def5678): the lot fails with it")], 7)[0], "def5678"),
    ]

    def on_board(text: str, at_: str, n: int) -> dict:
        return {"body": text, "createdAt": at_, "url": f"https://github.com/o/r/pull/9#issuecomment-{n}"}

    def in_pr(text: str, at_: str) -> dict:
        return {"body": text, "created_at": at_}

    asked = [on_board("Lander: #7 holds (head abc1234)\n\nalone on main, none lost", "2026-12-11T04:00:00Z", 1),
             on_board("Lander: lot of 04:05 UTC: #7 (`abc1234`), #70 (`def5678`) with `main` `1234567`, one CI run.", "2026-12-11T04:05:00Z", 2),
             on_board("Junco: URGENT for Lander, please stop the lot before landing #7: 56 lines lost", "2026-12-11T04:06:00Z", 3),
             on_board("Junco: #70 and #17 hold", "2026-12-11T04:07:00Z", 4)]
    inside = [in_pr("Heron: finished, the checks pass", "2026-12-11T03:50:00Z"),
              in_pr("Lander: #7 is taken, as it is at head `abc1234`. Push nothing more to it", "2026-12-11T04:05:01Z"),
              in_pr("Junco: 56 LOST lines of 13,825 on a page of my own; the generator follows", "2026-12-11T04:06:30Z")]
    told = notes_about(7, inside, asked, "Heron")
    cases += [
        ("landed N, a note: what another wrote in #7 and on the board about #7 since its agent's last word, oldest first",
         [line[:22] + line[22:].split(":")[0] for line in told],
         ["2026-12-11 04:00 UTC: Lander", "2026-12-11 04:06 UTC: Junco", "2026-12-11 04:06 UTC: Junco"]),
        ("...not what `taken` and the lot's line say by themselves, and not a line about #70 or #17",
         [("is taken" in " ".join(told)), ("lot of 04:05" in " ".join(told)), ("#70 and #17" in " ".join(told))], [False, False, False]),
        ("...none when its agent has answered after them, in #7",
         notes_about(7, inside + [in_pr("Heron: read both; the 56 are mine to mend, #7 is a draft again", "2026-12-11T04:08:00Z")], asked, "Heron"), []),
        ("...nor is the landing session's answer to the agent's own line (`watch.sh answer N`), which wants none back",
         notes_about(7, inside + [in_pr("Heron: read both", "2026-12-11T04:08:00Z"), in_pr("Lander: #7: read. Heron's line is an acknowledgment; #7 stays", "2026-12-11T04:09:00Z")], asked, "Heron"), []),
        ("...and a return is not a note: `sent_back` says that one",
         notes_about(7, [in_pr("Lander: #7 is yours again (head abc1234): 56 lines lost", "2026-12-11T04:09:00Z")], [], "Heron"), []),
        ("the board read again: what was read before, and the end of it as it is now, each comment once",
         [c["url"][-1] for c in joined(asked[:3], asked[1:])], ["1", "2", "3", "4"]),
        ("...an end that does not reach back to what was read: the board is read anew",
         joined(asked[:1], asked[2:]), None),
        ("...and nothing read before, or no end: the other", [joined([], asked[2:]) == asked[2:], joined(asked[:1], []) == asked[:1]], [True, True]),
    ]

    # A watch that ends does not end the wait (11 December 2026): an hour
    # after it, counted from the minute of its OFF line.
    quiet_board = [said("Lander: WATCH ON until 2026-11-23 12:00 UTC. Last look 2026-11-23 05:00 UTC.")]
    old_off = [said("Lander: WATCH OFF. It landed #1 and #2.")]
    waited = [(waits_on_until(watch_state(lines, at(when)), at(when)) or at("2000-01-01 00:00")).strftime("%H:%M")
              for lines, when in (([off_now], "2026-11-23 06:01"), ([off_now], "2026-11-23 07:00"), ([off_now], "2026-11-23 07:01"),
                                  (quiet_board, "2026-11-23 12:01"), (quiet_board, "2026-11-23 13:00"),
                                  (quiet_board, "2026-11-23 05:31"), (quiet_board, "2026-11-23 05:10"),
                                  ([said("Heron: hello")], "2026-11-23 07:00"), (old_off, "2026-11-23 06:02"))]
    cases += [
        ("a watch that ended: its agent waits on for an hour, from the minute of the OFF line; over, from its announced end; "
         "quiet, from the minute it went quiet; not while one is on, not when there never was one, not on an OFF line with no minute",
         waited, ["07:01", "07:01", "00:00", "13:00", "00:00", "06:30", "00:00", "00:00", "00:00"]),
        ("...`merge N` within that hour: wait with `landed N`, and nothing of ending the turn",
         [(text.startswith("do not merge: no watch is on"), "check_pr.py landed 7" in text, "end the turn" in text, NOBODY_MERGES in text)
          for text in [last_lines(7, watch_state([off_now], at("2026-11-23 06:30")), at("2026-11-23 06:30"))]],
         [(True, True, False, True)]),
        ("...and after it: end the turn, and begin the next one with the command that says what was written meanwhile",
         [(text.startswith("do not merge: no watch is on"), "check_pr.py landed 7" in text, "end the turn" in text,
           "begin with `python3 tools/ci/check_pr.py`" in text)
          for text in [last_lines(7, watch_state([off_now], at("2026-11-23 07:30")), at("2026-11-23 07:30"))]],
         [(True, False, True, True)]),
        ("...`landed N` between two watches: run it again until the hour is up, with the hour",
         [word in between_watches(7, "no watch is on", at("2026-11-23 07:01"))
          for word in ("no watch is on; the last one ended less than 60 minutes ago", "Do not end the turn yet", "until 07:01 UTC",
                       "push nothing more to it")],
         [True] * 4),
        ("...and the status comment of a watch that is off says so too",
         "go on waiting with `python3 tools/ci/check_pr.py landed N`" in WATCH_OFF_TEXT and "end the turn and tell the person" not in WATCH_OFF_TEXT,
         True),
    ]

    # Every comment of a pull request, a hundred to a page.
    asked_pages: list[int] = []

    def pages_of(sizes: list):
        def fetch(page: int):
            asked_pages.append(page)
            size = sizes[page - 1] if page <= len(sizes) else 0
            return None if size is None else [{"n": (page - 1) * 100 + i} for i in range(size)]
        return fetch
    counted = []
    for sizes in ([3], [100, 100, 40], [100, 0], [100, None], [100] * 12):
        del asked_pages[:]
        counted.append((len(all_pages(pages_of(sizes))), len(asked_pages)))
    cases += [
        ("the comments of a pull request, all of them: one page that is not full; three pages; a full page and an empty one; "
         "a page that cannot be read is none at all; and no more than ten pages",
         counted, [(3, 1), (240, 3), (100, 2), (0, 2), (1000, 10)]),
        ("...in the order GitHub gives them", [c["n"] for c in all_pages(pages_of([100, 2]))][98:], [98, 99, 100, 101]),
    ]

    # The first command of a turn says what was written about the branch's own pull request.
    theirs = [{"number": 7, "title": "A change (Phase 7, finding 7)", "headRefName": "arena/abc", "headRefOid": "abc1234" + "0" * 33,
               "body": "Task: a row\nFiles: src/a.cpp\nPhase and finding: this pull request's number\nAgent: Heron\n"},
              {"number": 8, "title": "WATCH: 11 December", "headRefName": "arena/def", "headRefOid": "d" * 40, "body": ""},
              {"number": 9, "title": "BOARD: finished pull requests are handed over here", "headRefName": "board", "headRefOid": "e" * 40, "body": ""}]
    returned = [on_board("Lander: #7 is yours again (head abc1234): 56 lines lost on a page of every property", "2026-12-11T04:09:00Z", 5)]
    cases += [
        ("the pull request of the branch a checkout is on: its own; none on a branch with none, on a detached head, "
         "and a landing session's own is not one",
         [(own_pull_request(theirs, branch) or {}).get("number") for branch in ("arena/abc", "arena/xyz", "HEAD", "", "arena/def", "board")],
         [7, None, None, None, None, None]),
        ("check_pr.py with no argument, on the branch of a pull request that was sent back at its head: says so, with what was written",
         [(len(lines), lines[0].startswith("!! #7, your pull request, is yours again. The landing session wrote:\n\nLander: #7 is yours again (head abc1234): 56 lines lost"),
           "check_pr.py merge 7" in lines[0]) for lines in [written_to_you(theirs[0], 9, returned, [])]],
         [(1, True, True)]),
        ("...not when the head has moved since",
         written_to_you(dict(theirs[0], headRefOid="f" * 40), 9, returned, []), []),
        ("...a note that is no return, in #7 or on the board: the lines, and that they stay until they are answered",
         [(len(lines), lines[0].startswith("!! written about #7, your pull request, since your last word there, in #7 or on the board (#9):"),
           lines[0].count("2026-12-11 04:0"), "your name first" in lines[0]) for lines in [written_to_you(theirs[0], 9, asked, inside)]],
         [(1, True, 3, True)]),
        ("...both, the return first", [line[:22] for line in written_to_you(theirs[0], 9, asked + returned, inside)],
         ["!! #7, your pull reque", "!! written about #7, y"]),
        ("...and nothing when its agent has answered, or when the board could not be read and #7 says nothing",
         [written_to_you(theirs[0], 9, asked, inside + [in_pr("Heron: read both; the 56 are mine to mend", "2026-12-11T04:08:00Z")]),
          written_to_you(theirs[0], 9, None, [])],
         [[], []]),
    ]

    def check(name: str, conclusion: str | None, status: str = "COMPLETED", started: str = "2026-11-23T05:00:00Z") -> dict:
        return {"__typename": "CheckRun", "name": name, "conclusion": conclusion, "status": status, "startedAt": started}

    green = [check(f"job {n}", "SUCCESS") for n in range(12)]
    cases += [
        ("no check on the head: none", rollup([]), ("none", [])),
        ("twelve green jobs: passed", rollup(green), ("passed", [])),
        ("a neutral job is green",
         rollup(green + [check("other", "NEUTRAL")]), ("passed", [])),
        ("two jobs passed and ten were skipped: the short run, not a whole one",
         rollup(green[:2] + [check(f"heavy {n}", "SKIPPED") for n in range(10)]), ("short", [])),
        ("a short run that is still going is running",
         rollup([check("job 0", "SUCCESS"), check("job 1", None, "IN_PROGRESS")] + [check(f"heavy {n}", "SKIPPED") for n in range(10)])[0],
         "running"),
        ("a short run whose build failed has failed",
         rollup([check("job 0", "FAILURE"), check("job 1", "SUCCESS")] + [check(f"heavy {n}", "SKIPPED") for n in range(10)])[0],
         "failed"),
        ("the same from the other API",
         [state_of(jobs)[0] for jobs in ([], [("a", "completed", "success")] * 12,
                                         [("a", "completed", "success"), ("b", "completed", "skipped")],
                                         [("a", "in_progress", ""), ("b", "completed", "skipped")],
                                         [("a", "completed", "failure"), ("b", "completed", "skipped")])],
         ["none", "passed", "short", "running", "failed"]),
        ("a short run on the head while a watch is on: that is what the landing session takes",
         verdict(head_state="short", ran_state="short", watch_on=True), ([True, True], False)),
        ("a short run on the head and no watch: nobody merges on two jobs",
         verdict(head_state="short", ran_state="short"), ([True, False], False)),
        ("no run on the head, the one before it was short, no watch: the same",
         verdict(head_state="none", ran_on="b" * 40, ran_state="short", since=["README.md"]), ([True, False], False)),
        ("one job still running: running, and it is named",
         rollup(green[:11] + [check("job 11", None, "IN_PROGRESS")]), ("running", ["job 11: in_progress"])),
        ("one job failed and all are done: failed",
         rollup(green[:11] + [check("job 11", "FAILURE")]), ("failed", ["job 11: failure"])),
        ("a job that was run again: its last attempt counts",
         rollup(green[:11] + [check("job 11", "FAILURE", started="2026-11-23T05:00:00Z"),
                              check("job 11", "SUCCESS", started="2026-11-23T05:30:00Z")]), ("passed", [])),
        ("a cancelled run is not a green one",
         rollup(green[:11] + [check("job 11", "CANCELLED")])[0], "failed"),
    ]

    def waiting(title: str = "A change (Phase 5, finding 7)", checks: list[dict] | None = None, head: str = "f" * 40,
                files: tuple[str, ...] = ("src/a.cpp", "README.md"), mergeable: str = "MERGEABLE", number: int = 7) -> dict:
        return {"number": number, "title": title, "headRefOid": head, "mergeable": mergeable, "isDraft": False,
                "statusCheckRollup": green if checks is None else checks, "files": [{"path": path} for path in files]}

    gone = retired_names(["# a remark", "Rowan  2026-11-25  its sandbox no longer worked", "", "Vega 2026-12-03 nothing open",
                          "not a line of it", "Heron said so"])
    under = "Task: a row\nFiles: `src/a.cpp`\nPhase and finding: this pull request's number\nAgent: {}\n"
    cases += [
        ("the file of retired chats is read by name and day; a remark, or a line without a day, is no name",
         gone, {"rowan": ("Rowan", "2026-11-25"), "vega": ("Vega", "2026-12-03")}),
        ("a claim under a retired chat's name is refused first of all, however the name is written, and told what to do",
         [(blocking, text[:93]) for blocking, text in claim_problems(
             claim(under.format("VEGA")), [], Main({1}, {1}, {1}, {1}, 1, 1), retired=gone)][:1],
         [(True, "`Agent: Vega` is the name of a chat the person retired on 2026-12-03 (`tools/ci/retired.txt`)")]),
        ("...and no other name is, nor any name when the file could not be read",
         [retired_note("Heron", gone), retired_note("Vega", {}), retired_note("Vega", None), retired_note(None, gone),
          [text for blocking, text in claim_problems(claim(under.format("Vega")), [], Main({1}, {1}, {1}, {1}, 1, 1))
           if "retired" in text]],
         [None, None, None, None, []]),
        ("finished and green under a retired name: the landing session does not take it, and says that before anything else",
         [why_not_taken(dict(waiting(title=title), body=under.format("Vega")), board, retired=gone)[:66]
          for title in ("A change", "WIP: a change")],
         ["its `Agent:` line names Vega, a chat the person retired on 2026-12-03"[:66]] * 2),
        ("...and the same pull request under a name that is not retired is taken",
         why_not_taken(dict(waiting(), body=under.format("Heron")), board, retired=gone), ""),
    ]

    cases += [
        ("finished, green, mergeable: the landing session takes it, and nobody had to ask",
         why_not_taken(waiting(), board), ""),
        ("GitHub has not worked out yet whether it merges (UNKNOWN): taken, and git is asked",
         why_not_taken(waiting(mergeable="UNKNOWN"), board), ""),
        ("a title that begins with WIP: is not finished",
         why_not_taken(waiting(title="WIP: a change"), board), "its title still begins with WIP:"),
        ("`merge N` of a draft under WIP: names the command that takes the WIP: off",
         wip_still_on(670, "WIP: A failed clone keeps its sources", True), 
         "the title still begins with WIP:. When the work is finished, `python3 tools/ci/ghpost.py title 670 'A failed clone keeps its sources'` takes it off, and `gh pr view 670 --json title,isDraft` shows whether it did: `gh pr edit` fails in the sandboxes (\"Projects (classic) is being deprecated\", exit 1) and changes nothing"),
        ("...of one that was made ready under WIP: it says that the title did not follow (#670, three times); "
         "a quote in the title is quoted",
         wip_still_on(670, "WIP: a clone's sources", False), 
         "the title still begins with WIP:, and #670 is no draft: it was made ready, and the title did not follow. To every tool it is not finished, and the landing session makes it a draft again. When the work is finished, `python3 tools/ci/ghpost.py title 670 'a clone'\\''s sources'` takes it off, and `gh pr view 670 --json title,isDraft` shows whether it did: `gh pr edit` fails in the sandboxes (\"Projects (classic) is being deprecated\", exit 1) and changes nothing"),
        ("a pull request with no change in it is a claim, whatever its title says: nothing to land",
         why_not_taken(waiting(title="Claim: the root layout box", files=()), board)[:62],
         "it changes no file: there is nothing in it to land. If it is a"),
        ("...and saying that it is taken does not make it something to land",
         why_not_taken(waiting(title="Claim: the root layout box", files=(), checks=[]),
                       board + [said("Lander: lot of 03:01 UTC: #7 (`fffffff`) with `main` `1234567`, one CI run.")])[:19],
         "it changes no file:"),
        ("a draft is not finished whatever its title says, and is told so in its own words",
         why_not_taken(dict(waiting(), isDraft=True), board), "it is a draft: `gh pr ready 7` when it is finished"),
        ("CI still running on a finished pull request: taken, its run and the lot's go side by side",
         why_not_taken(waiting(checks=green[:11] + [check("job 11", None, "QUEUED")]), board), ""),
        ("CI failed: not taken, and the job is named",
         why_not_taken(waiting(checks=green[:11] + [check("job 11", "FAILURE")]), board),
         "CI failed on its head commit (job 11: failure)"),
        ("no run on the head of an engine change: not taken",
         why_not_taken(waiting(checks=[]), board), "no CI run on its head commit"),
        ("...unless the landing session has said it took that very head: its code was green, and the lot's run is its run",
         why_not_taken(waiting(checks=[]), board + [said("Lander: lot of 03:01 UTC: #5 (`aaaaaaa`), #7 (`fffffff`) with `main` `1234567`, one CI run.")]), ""),
        ("taken at another head than the one it has now: the rule as before",
         why_not_taken(waiting(checks=[]), board + [said("Lander: lot of 03:01 UTC: #7 (`eeeeeee`) with `main` `1234567`, one CI run.")]),
         "no CI run on its head commit"),
        ("taken, and sent back since: not taken",
         taken_at([said("Lander: lot of 03:01 UTC: #7 (`fffffff`) with `main` `1234567`."), said("Lander: #7 is yours again (head fffffff): a row")], 7), None),
        ("a lot line that names other pull requests says nothing of this one",
         taken_at([said("Lander: lot of 03:01 UTC: #17 (`fffffff`), #70 (`fffffff`) with `main` `1234567`.")], 7), None),
        ("the last lot of a watch is a lot",
         taken_at([said("Lander: **the last lot of this watch**, 23:41 UTC: #7 (`abcdef0`) as it is")], 7), None if not LOT_RE.match("Lander: **the last lot of this watch**, 23:41 UTC: #7 (`abcdef0`) as it is") else "abcdef0"),
        ("no run on the head of a change to documents only: taken, the lot's run is its run",
         why_not_taken(waiting(checks=[], files=("AGENTS.md", "docs/phases/5-a.md")), board), ""),
        ("...not under a rule on main, which merges no head without a run (BLOCKED): its agent is told what starts one (#548)",
         [why_not_taken(dict(waiting(checks=[], files=files), mergeStateStatus="BLOCKED"), board, lambda pr: "b" * 40)[:70]
          for files in (("AGENTS.md", "docs/phases/5-a.md"), ("src/a.cpp",))],
         ["no CI run on its head commit, and since the rule on main GitHub merges"] * 2),
        ("...and BLOCKED says nothing of a head that has a run: taken while it goes, as before",
         why_not_taken(dict(waiting(checks=[check("Build", None, "IN_PROGRESS")]), mergeStateStatus="BLOCKED"), board), ""),
        ("a pull request with a short run is taken: the lot's run is the whole one",
         why_not_taken(waiting(checks=green[:2] + [check(f"heavy {n}", "SKIPPED") for n in range(10)]), board), ""),
        ("in conflict with main: not taken",
         why_not_taken(waiting(mergeable="CONFLICTING"), board), "it conflicts with main"),
        ("sent back at this very head: left alone until the head is another one",
         why_not_taken(waiting(head="abc1234" + "0" * 33), board),
         "it was sent back at this head commit (abc1234) and has not changed since"),
        ("sent back at a head before this one: taken again",
         why_not_taken(waiting(head="1234abc" + "0" * 33), board), ""),
        ("the board and a watch are never taken",
         [why_not_taken(waiting(title=t), board) for t in ("BOARD: hand-overs", "WATCH: 23 November")],
         ["it is the board or a watch"] * 2),
        ("work in progress that is no draft is told how to become one (#449, #491); a draft and a finished one are told nothing",
         [(draft_note(7, title, is_draft) or "")[:76] for title, is_draft in (("WIP: a change", False), ("WIP: a change", True),
                                                                               ("A change", False), ("A change", True))],
         ["#7 is work in progress and no draft. Make it one now, `gh pr ready 7 --undo`", "", "", ""]),
        ("a board that is not there is no watch; one that is there and was not read says nothing either way (#547)",
         [board_state(board, comments) for board, comments in ((None, None), (219, None), (219, []), (219, [{"body": "x"}]))],
         ["none", "unread", "read", "read"]),
        ("...and what an agent is told then names the board and starts nothing",
         UNREAD.format(board=219)[:60], "the board (#219) could not be read, three times over, so it "),
        ("the board is asked three times before it is given up, and not at all when there is none",
         (board_comments(None), len(inspect.signature(board_comments).parameters["pauses"].default)), (None, 3)),
        ("claim N of a claim that is right and a draft: ok, and nothing else",
         claim_end(7, "Phase 7, finding 7", False, None, lambda: 1 // 0),
         [("ok", "#7: Phase 7, finding 7; no earlier open pull request has its numbers or its files")]),
        ("...of one that is right and no draft: ok for the numbers, refused for the draft, and no other numbers offered "
         "(#515, #521, #532, #539: four claims of one agent, each told so in a note under \"ok\")",
         [(kind, text[:36]) for kind, text in claim_end(7, "Phase 7, finding 7", False, "#7 is work in progress and no draft.", lambda: 1 // 0)],
         [("ok", "#7: Phase 7, finding 7; no earlier o"), ("no", "#7 is work in progress and no draft.")]),
        ("...of one whose numbers are somebody else's: the next numbers, and the draft is still said",
         (claim_end(7, "Phase 6, finding 6", True, None, lambda: "the next pair"),
          claim_end(7, "Phase 6, finding 6", True, "no draft", lambda: "the next pair")),
         ([("note", "the next pair")], [("note", "the next pair"), ("no", "no draft")])),
        ("no run on the head of an engine change that is a green commit with main merged in by git alone: taken (#492)",
         why_not_taken(waiting(checks=[]), board, lambda pr: "b" * 40), ""),
        ("...not when it is no such head",
         why_not_taken(waiting(checks=[]), board, lambda pr: None), "no CI run on its head commit"),
        ("...and git is not asked about a head that has a run, nor about one with WIP: in its title",
         [why_not_taken(pr, board, lambda pr: 1 // 0) for pr in (waiting(), waiting(title="WIP: a change", checks=[]))],
         ["", "its title still begins with WIP:"]),
        ("such a head while a watch is on: `merge N` says it is taken as it is, with no run of its own",
         verdict(**no_run, since=["ROADMAP.md", "src/js/JsEval.cpp"], merged_alone=True, watch_on=True), ([True, True], False)),
        ("...the same when the run on the commit before it was the short one",
         verdict(**no_run, ran_state="short", since=["ROADMAP.md", "src/js/JsEval.cpp"], merged_alone=True, watch_on=True),
         ([True, True], False)),
        ("...a watch does not take a head whose code changed since the run",
         verdict(**no_run, since=["ROADMAP.md", "src/js/JsEval.cpp"], watch_on=True), ([True, False], False)),
        ("...with no watch on somebody merges on it, so it needs its run, and the agent is told how to get one",
         [(ok, text[-len(UNMARKED_END):]) for state in ("passed", "short") for ok, text in ci_verdict(Evidence(
             head="a" * 40, behind=0, main_files=[], pr_files=["src/a.cpp", "README.md"], head_state="none", head_bad=[],
             ran_on="b" * 40, ran_state=state, since=["ROADMAP.md", "src/js/JsEval.cpp"], merged_alone=True))[0]],
         [(True, "main is in the head commit aaaaaaa"[-len(UNMARKED_END):]), (False, UNMARKED_END)] * 2),
        ("what the check runs of a commit say, as the landing session's tool reads them",
         [run_says([{"status": status, "conclusion": conclusion} for status, conclusion in runs])
          for runs in ([("completed", "success")] * 18,
                       [("completed", "success")] * 7 + [("completed", "skipped")] * 11,
                       [("completed", "success")] * 25 + [("completed", "skipped")] * 11,
                       [("completed", "success")] * 2 + [("completed", "skipped")] * 16,
                       [("completed", "success")] + [("completed", "skipped")] * 17,
                       [("completed", "success")] * 9,
                       [("completed", "success")] * 17 + [("completed", "failure")],
                       [("completed", "success")] * 6 + [("completed", "timed_out")] + [("completed", "skipped")] * 11,
                       [("completed", "success")] * 7 + [("completed", "skipped")] * 11 + [("completed", "cancelled")] * 18,
                       [("completed", "success")] * 6 + [("in_progress", None)] + [("completed", "skipped")] * 11,
                       [])],
         ["green", "green", "green", "green", "", "", "failed", "failed", "", "", ""]),
        ("a head with no run whose code is the code of a commit that was green (a repository made for the question)",
         leaning_heads(), LEANING_HEADS),
        ("while a watch is on, a main that moved by engine code is the landing session's: the agent is not told to merge it",
         verdict(**moved, main_files=["src/js/JsEval.cpp"], watch_on=True), ([True, True], False)),
        ("...and with no watch on it is still the agent's, as it was",
         verdict(**moved, main_files=["src/js/JsEval.cpp"]), ([False, True], False)),
        ("...a watch does not make a failed run good",
         verdict(**moved, main_files=["src/js/JsEval.cpp"], head_state="failed", head_bad=["Build: failure"],
                 watch_on=True), ([True, False], False)),
    ]

    run_of_main = {"databaseId": 45705344585, "headSha": "9fd0d22" + "0" * 33, "status": "completed", "conclusion": "failure"}
    jobs_of_main = [{"name": "Documentation shape", "conclusion": "failure"},
                    {"name": "Build & unit tests", "conclusion": "failure"},
                    {"name": "Render reftests (pixels)", "conclusion": "success"},
                    {"name": "Sanitizers: fuzzing", "conclusion": None},
                    {"name": "Deep and oversized pages: the dumps", "conclusion": "timed_out"},
                    {"name": "JavaScript conformance (Node-verified corpus)", "conclusion": "failure"}]
    broken_main = ("`main` is broken at 9fd0d22: 4 job(s) of its own CI run failed (Build & unit tests, Deep and oversized "
                   "pages: the dumps, Documentation shape and 1 more). `python3 tools/ci/run_report.py --run 45705344585` says why.")
    breaking_main = "`main` is broken at 9fd0d22: 1 job(s) of its own CI run failed so far (Documentation shape). `python3"
    cases += [
        ("main's newest run with every job passed or going: nothing is said",
         main_note(run_of_main, [job for job in jobs_of_main if job["conclusion"] in ("success", None)]), None),
        ("no run on main at all: nothing is said", main_note(None, []), None),
        ("a job of main's own run failed: the commit, how many, three names, and the run to read",
         (main_note(run_of_main, jobs_of_main) or "")[:len(broken_main)], broken_main),
        ("...and while that run is still going it says so: one failed job is enough",
         (main_note({**run_of_main, "status": "in_progress", "conclusion": None}, jobs_of_main[:1]) or "")[:len(breaking_main)],
         breaking_main),
        ("a job that was cancelled or skipped is not a failed one",
         main_note(run_of_main, [{"name": "a", "conclusion": "cancelled"}, {"name": "b", "conclusion": "skipped"}]), None),
        ("the newest run on main, as the API lists it, is read as main_note takes it",
         newest_run_on_main({"total_count": 2, "workflow_runs": [
             {"id": 45705344585, "head_sha": "9fd0d22" + "0" * 33, "status": "completed", "conclusion": "failure", "event": "push"},
             {"id": 1, "head_sha": "a" * 40, "status": "completed", "conclusion": "success"}]}), run_of_main),
        ("...and the note it gives is the same one",
         (main_note(newest_run_on_main({"workflow_runs": [{"id": 45705344585, "head_sha": "9fd0d22" + "0" * 33,
                                                             "status": "completed", "conclusion": "failure"}]}),
                    jobs_of_main) or "")[:len(broken_main)], broken_main),
        ("the API lists no run, or answers something else: no run", 
         [newest_run_on_main(answer) for answer in ({}, {"workflow_runs": []}, None, {"message": "Not Found"})], [None] * 4),
        ("a lookup that failed says that it failed, in one line, and how to look",
         unread_main_note("unknown flag: --event\n\nUsage:  gh run list [flags]\n")[:101],
         "whether `main` is broken could not be read here (unknown flag: --event Usage: gh run list [flags]). L"),
    ]

    # 5 December 2026: f107184 is the merge of #826, whose head 66ea36d had
    # `main` in it; one job failed on the merge that had passed on the head.
    merge_826 = {"sha": "f107184" + "0" * 33, "commit": {"tree": {"sha": "65d7c7e4a094"}},
                 "parents": [{"sha": "7e26a94" + "0" * 33}, {"sha": "66ea36d" + "0" * 33}]}
    head_826 = {"sha": "66ea36d" + "0" * 33, "tree": {"sha": "65d7c7e4a094"}}
    run_826 = {"id": 47548406387, "head_sha": "66ea36d" + "0" * 33, "status": "completed", "conclusion": "success"}
    jobs_826 = [{"name": "Sanitizers: unit suites", "conclusion": "success"},
                {"name": "Build & unit tests", "conclusion": "success"},
                {"name": "Sanitizers: fuzzing", "conclusion": "skipped"}]
    unit = ["Sanitizers: unit suites"]
    twin_826 = {"sha": "66ea36d" + "0" * 33, "run": 47548406387, "began": "2026-12-05T17:32:11Z"}
    run_826["created_at"] = "2026-12-05T17:32:11Z"
    run_f107184 = {"databaseId": 47552239347, "headSha": "f107184" + "0" * 33, "status": "completed", "conclusion": "failure"}
    flaky_main = ("`main` is not broken at f107184, though 1 job(s) of its own CI run failed (Sanitizers: unit suites): the "
                  "same tree passed it in run 47548406387, on 66ea36d, the head that was merged.")
    # 6 December 2026: 45dbe62 is the merge of #829, whose head 2992f9e had
    # passed "Documentation shape" at 02:58; from 03:04 a test in it failed
    # by the clock.
    docs = ["Documentation shape"]
    docs_failed = [{"name": "Documentation shape", "conclusion": "failure"}, {"name": "Build & unit tests", "conclusion": "success"}]
    docs_passed = [{"name": "Documentation shape", "conclusion": "success"}]
    run_45dbe62 = {"databaseId": 47602253317, "headSha": "45dbe62" + "0" * 33, "status": "completed", "conclusion": "failure"}
    twin_829 = {"sha": "2992f9e" + "0" * 33, "run": 47600829058, "began": "2026-12-06T02:57:50Z"}
    clock_main = ("`main`'s own CI run at 45dbe62 failed in 1 job(s) (Documentation shape), and so have runs on 2 other "
                  "commits since, with none that passed it.")
    cases += [
        ("the merge has the tree of the head that was merged, and the failed job passed there: that run is found",
         same_tree_pass(merge_826, head_826, [(run_826, jobs_826)], unit), twin_826),
        ("...and main is then called not broken, with that run and the run to read",
         (main_note(run_f107184, [{"name": "Sanitizers: unit suites", "conclusion": "failure"}], twin_826) or "")[:len(flaky_main)],
         flaky_main),
        ("...which still names the run whose report has the test",
         "run_report.py --run 47552239347` names the test" in
         (main_note(run_f107184, [{"name": "Sanitizers: unit suites", "conclusion": "failure"}], twin_826) or ""), True),
        ("without such a run the same failure is a broken main, as before",
         (main_note(run_f107184, [{"name": "Sanitizers: unit suites", "conclusion": "failure"}]) or "")[:35],
         "`main` is broken at f107184: 1 job("),
        ("a job that was skipped on the head did not pass there: nothing is found",
         same_tree_pass(merge_826, head_826, [(run_826, jobs_826)], ["Sanitizers: fuzzing"]), None),
        ("two jobs failed and one of them did not pass on the head: nothing is found",
         same_tree_pass(merge_826, head_826, [(run_826, jobs_826)], ["Build & unit tests", "Sanitizers: fuzzing"]), None),
        ("an older run on the head has them all, a newer one was cut short: the older one is found",
         same_tree_pass(merge_826, head_826,
                        [({**run_826, "id": 2, "conclusion": "cancelled"}, [{"name": "Sanitizers: unit suites", "conclusion": "cancelled"}]),
                         (run_826, jobs_826)], unit), twin_826),
        ("the merge's tree is not the head's (main was not in the head): nothing is found",
         same_tree_pass(merge_826, {**head_826, "tree": {"sha": "0000"}}, [(run_826, jobs_826)], unit), None),
        ("a commit with one parent (a push, a squash) has no head that was merged: nothing is found",
         same_tree_pass({**merge_826, "parents": merge_826["parents"][:1]}, head_826, [(run_826, jobs_826)], unit), None),
        ("a run on another commit does not count",
         same_tree_pass(merge_826, head_826, [({**run_826, "head_sha": "a" * 40}, jobs_826)], unit), None),
        ("what was asked for is not the second parent: nothing is found",
         same_tree_pass(merge_826, {**head_826, "sha": "a" * 40}, [(run_826, jobs_826)], unit), None),
        ("an answer that is no commit at all: nothing is found, and nothing is thrown",
         [same_tree_pass(answer, head_826, [(run_826, jobs_826)], unit) for answer in (None, {}, {"message": "Not Found"})],
         [None] * 3),
        ("the line of a test that fails sometimes says to ask again when the own run fails in the same job",
         "If your own run fails in the same job, ask again" in
         (main_note(run_f107184, [{"name": "Sanitizers: unit suites", "conclusion": "failure"}], twin_826) or ""), True),
        ("runs since, on other commits: two that failed in the job, one that passed it elsewhere",
         runs_since([({"head_sha": "a" * 40}, docs_failed), ({"head_sha": "b" * 40}, docs_failed),
                     ({"head_sha": "c" * 40}, docs_passed)], docs), {"failed": 2, "passed": 1}),
        ("...two runs on one commit count once, and a commit where it failed and then passed is one that passed",
         runs_since([({"head_sha": "a" * 40}, docs_failed), ({"head_sha": "a" * 40}, docs_failed),
                     ({"head_sha": "b" * 40}, docs_failed), ({"head_sha": "b" * 40}, docs_passed)], docs),
         {"failed": 1, "passed": 1}),
        ("...a run where the job was skipped, was cut or is still going says nothing",
         runs_since([({"head_sha": "a" * 40}, [{"name": "Documentation shape", "conclusion": "skipped"}]),
                     ({"head_sha": "b" * 40}, [{"name": "Documentation shape", "conclusion": None}]),
                     ({"head_sha": "c" * 40}, [{"name": "Documentation shape", "conclusion": "cancelled"}]),
                     ({"head_sha": "d" * 40}, [])], docs), {"failed": 0, "passed": 0}),
        ("every run since failed in it, on two commits: no merge did it and it is no chance; nothing can be merged",
         (main_note(run_45dbe62, docs_failed, {**twin_829, "since": {"failed": 2, "passed": 0}}) or "")[:len(clock_main)],
         clock_main),
        ("...and that line tells the agent to say it first, and names the run that passed",
         [text in (main_note(run_45dbe62, docs_failed, {**twin_829, "since": {"failed": 2, "passed": 0}}) or "")
          for text in ("in run 47600829058, on 2992f9e", "Nothing can be merged while it fails", "say it first in your reply")],
         [True, True, True]),
        ("one run since failed and none passed: still a test that fails sometimes, and the line says what was seen",
         "One run on another commit has failed in it since, and none has passed it." in
         (main_note(run_45dbe62, docs_failed, {**twin_829, "since": {"failed": 1, "passed": 0}}) or ""), True),
        ("runs since failed and one passed: a test that fails sometimes, as before",
         (main_note(run_45dbe62, docs_failed, {**twin_829, "since": {"failed": 3, "passed": 1}}) or "")[:34],
         "`main` is not broken at 45dbe62, t"),
        ("no run since at all (the first minutes after the merge): a test that fails sometimes, with the advice to ask again",
         [(main_note(run_45dbe62, docs_failed, {**twin_829, "since": {"failed": 0, "passed": 0}}) or "")[:34],
          "One run on another commit" in (main_note(run_45dbe62, docs_failed, {**twin_829, "since": {"failed": 0, "passed": 0}}) or "")],
         ["`main` is not broken at 45dbe62, t", False]),
        ("failed_jobs: failure and timed_out, sorted; nothing else",
         failed_jobs([{"name": "b", "conclusion": "timed_out"}, {"name": "a", "conclusion": "failure"},
                      {"name": "c", "conclusion": "cancelled"}, {"name": "d", "conclusion": None}]), ["a", "b"]),
    ]

    blocked = "GitHub will not merge #7 as it is (it reports BLOCKED): the rule the person set on `main` wants a passed run of "
    two = ["Build & unit tests", "Documentation shape"]
    both = "`Build & unit tests`, `Documentation shape` on the head commit abc1234"
    no_run = ", and that commit has no run: it was pushed with the mark that skips CI. Push a commit without the mark"
    behind = "GitHub will not merge #7 as it is (it reports BEHIND): a rule on `main` wants `main` in the branch. Merge it"
    unnamed = blocked + "the checks it names on the head commit abc1234"
    classic = {"name": "main", "protected": True,
               "protection": {"enabled": True, "required_status_checks": {"enforcement_level": "everyone", "contexts": list(reversed(two)), "checks": []}}}
    ruleset = [{"type": "deletion"},
               {"type": "required_status_checks", "ruleset_id": 1,
                "parameters": {"strict_required_status_checks_policy": False,
                               "required_status_checks": [{"context": "Build & unit tests", "integration_id": 15368}]}}]
    cases += [
        ("no rule on main (the branch as GitHub gives it today, no ruleset): no names",
         required_from({"name": "main", "protected": False,
                        "protection": {"enabled": False, "required_status_checks": {"enforcement_level": "off", "contexts": [], "checks": []}}}, []), []),
        ("a rule set under Settings, Branches: its names, in order", required_from(classic, []), two),
        ("a ruleset: its names; a rule of another kind has none", required_from({}, ruleset), ["Build & unit tests"]),
        ("both at once: each name once", required_from(classic, ruleset), two),
        ("nothing could be read: no names", required_from(None, None), []),
        ("GitHub has nothing against the merge: nothing is said", rule_note("CLEAN", 7, "abc1234" * 5, "none", two), None),
        ("a check that is not required fails or is going (UNSTABLE): not the rule's business",
         rule_note("UNSTABLE", 7, "abc1234" * 5, "running", two), None),
        ("GitHub does not know yet, or was not asked: nothing is said",
         (rule_note("UNKNOWN", 7, "abc1234" * 5, "none", two), rule_note(None, 7, "abc1234" * 5, "none", [])), (None, None)),
        ("BLOCKED and the head has no run: the rule's names, the commit, and a push without the mark",
         (rule_note("BLOCKED", 7, "abc1234" * 5, "none", two) or "")[:len(blocked + both + no_run)],
         blocked + both + no_run),
        ("...and never --admin nor --auto, whatever the head's run says",
         [(rule_note("BLOCKED", 7, "abc1234" * 5, state, two) or "").endswith(
             "Never `gh pr merge --admin`, and not `--auto` either: `gh` offers both when it refuses")
          for state in ("none", "running", "failed", "passed", "short")], [True] * 5),
        ("a draft, or a title under WIP:, reports BLOCKED under the rule whatever ran on it: nothing is said of it "
         "(#487, 28 November: told to push an empty commit in the middle of its work)",
         [rule_note(state, 7, "abc1234" * 5, head_state, two, unfinished=True)
          for state in ("BLOCKED", "BEHIND") for head_state in ("none", "running", "passed")], [None] * 6),
        ("a watch is on and the head's own run is going: BLOCKED is no refusal, the landing session takes it meanwhile",
         [taken_while_it_runs(state, head_state, watch_on) for state, head_state, watch_on in (
             ("BLOCKED", "running", True), ("BLOCKED", "running", False), ("BLOCKED", "none", True), ("BLOCKED", "failed", True),
             ("BLOCKED", "passed", True), ("BEHIND", "running", True), ("CLEAN", "running", True), (None, "running", True))],
         [True] + [False] * 7),
        ("the mark that skips CI, as GitHub reads it: anywhere in the message, in five spellings, or as a trailer",
         [carries_skip_mark(message) for message in (
             "WATCH: the lot of 11:33 UTC, 28 November [skip ci]\n\nThe landing session's branch.",
             "Merge main\n\n[skip ci] a conflict in AGENTS.md", "notes [ci skip]", "[no ci] notes", "x [skip actions]",
             "x [actions skip]", "Notes\n\n\nskip-checks: true", "Start CI on the head", "skip the ci", "[Skip CI] in capitals",
             "Landed. [objects only]")],
         [True] * 7 + [False] * 4),
        ("BLOCKED while the head's run is going: ask again",
         "its run is still going: ask again when it has ended" in (rule_note("BLOCKED", 7, "abc1234" * 5, "running", two) or ""), True),
        ("BLOCKED though the head's run passed: the rule wants something else, and the person is told",
         "`gh pr checks 7 --required` shows" in (rule_note("BLOCKED", 7, "abc1234" * 5, "passed", two) or ""), True),
        ("the gate in the rule, and the head's run passed (every finished pull request, from the day the person adds "
         "it): no refusal, nobody to tell; a note that says who GitHub merges it for",
         [rule_note("BLOCKED", 7, "abc1234" * 5, head_state, two + [GATE]) for head_state in ("passed", "short")]
         + [waits_at_the_gate("BLOCKED", "passed", two + [GATE]), gate_note(7)[:44], gate_note(7).endswith(NEVER)],
         [None, None, True, "GitHub merges #7 for a watch only: the rule ", True]),
        ("...the same verdict without the gate in the rule is still the person's to hear of",
         [waits_at_the_gate("BLOCKED", "passed", two), "Tell the person" in (rule_note("BLOCKED", 7, "abc1234" * 5, "passed", two) or "")],
         [False, True]),
        ("...and with the gate in the rule a head with no run, one whose run is going and one whose run failed are "
         "told what they were told before, of the two checks of a run and not of the gate",
         [(waits_at_the_gate("BLOCKED", head_state, two + [GATE]),
           (rule_note("BLOCKED", 7, "abc1234" * 5, head_state, two + [GATE]) or "") == (rule_note("BLOCKED", 7, "abc1234" * 5, head_state, two) or "x"))
          for head_state in ("none", "running", "failed")], [(False, True)] * 3),
        ("...and GitHub's other verdicts are not the gate's", [waits_at_the_gate(state, "passed", two + [GATE])
                                                               for state in ("CLEAN", "UNSTABLE", "BEHIND", "DIRTY", None)], [False] * 5),
        ("BLOCKED and the names could not be read: it still says what is wanted",
         (rule_note("BLOCKED", 7, "abc1234" * 5, "none", []) or "")[:len(unnamed)], unnamed),
        ("BEHIND: main is wanted in the branch, and the person is told what that does to a lot",
         ((rule_note("BEHIND", 7, "abc1234" * 5, "passed", two) or "")[:len(behind)],
          "cannot land a lot of several pull requests" in (rule_note("BEHIND", 7, "abc1234" * 5, "passed", two) or ""),
          (rule_note("BEHIND", 7, "abc1234" * 5, "passed", two) or "").endswith("`gh` offers both when it refuses")),
         (behind, True, True)),
    ]

    names_stale = ["a head with main in it: quiet",
                   "39 commits behind and it does not merge: blocking, and it names the file",
                   "39 commits behind and it still merges: a note, not a refusal",
                   "a head this clone does not have: no answer, and it says so (it used to say main is in it)"]
    for name, (behind, why), wanted in zip(names_stale, stale, wanted_stale):
        real = globals()["staleness"]
        globals()["staleness"] = lambda head, sha, _b=behind, _w=why: (_b, _w)
        try:
            got = staleness_problems({"head": "abc1234"}, "deadbee")
        finally:
            globals()["staleness"] = real
        cases.append((name, got, wanted))

    table = ("# Rules\n\n## Open tasks\n\n| What is missing | Where | Spec and tests | How to start |\n|---|---|---|---|\n"
             "| **Dates have two names** since Phase 566: test262 607 → 608/634, one gained. | `src/a.cpp` | §1 | Go on. |\n"
             "| **Slots are properties**: names that begin with `%`. | `src/b.cpp` | §2 | Move them. |\n"
             "| **Radii are kept** since Phases 412 and 475. **Still open:** ellipses. | `src/c.cpp` | §3 | Go on. |\n\n## After\n")
    renamed = table.replace("608", "609")
    rows_table = table.split("\n")
    filed_table = ("# Rules\n\n## Open tasks\n\n| Task | Files | Described in | Note |\n| :--- | :--- | :--- | :--- |\n"
                   "| **The network fuzzer is not yet a make target or a sanitizer-run part** "
                   "([task](docs/tasks/688-wire-fuzz-network-into-make-and-ci.md)) | `Makefile` | | |\n| | | | |\n"
                   "| ~~**Slots are properties**~~ **Done in Phase 629** ([task](docs/tasks/slots.md)) | | | |\n| | | | |\n"
                   "| **AVIF, still: an AV1 intra-frame decoder.** There is no AV1 decoder. | `src/render/ImageDecoder.cpp` "
                   "| Phase 172 | Several sessions. |\n\n## After\n").split("\n")
    first = dict(claim("Task: Slots are properties: all of it\nFiles: `src/z.cpp`\nPhase and finding: this pull request's number\nAgent: Virel\n"),
                 number=629)
    later = dict(claim("Task: \"Slots are properties\": the shortcut\nFiles: `src/b.cpp`\nPhase and finding: this pull request's number\nAgent: Heron\n"),
                 number=632)
    clone = dict(claim("Task: Same-agent structuredClone detaches transfers before serialization\nFiles: src/js/BuiltinsObject.cpp, "
                       "src/js/TypedArray.cpp\nPhase and finding: this pull request's number\nAgent: Virel\n"), number=642)
    twin = dict(claim("Task: AGENTS.md row 14's recorded twin (finding 640): a failed `structuredClone` detaches its transfer sources "
                      "before its value is read\nFiles: `src/js/BuiltinsObject.cpp`\nPhase and finding: this pull request's number\n"
                      "Agent: Dotterel\n"), number=643)
    in_render = lambda name: name in ("src/render/", "src/render/Paint.cpp", "tests/font/")
    woff = dict(claim("Task: fonts\nFiles: `src/render/Woff.cpp`, `src/render/Paint.cpp`\nPhase and finding: this pull request's number\n"
                      "Agent: Virel\n"), number=652, phase=652, finding=652)
    whole = dict(claim("Task: animation\nFiles: `src/render/` (the paint path)\nPhase and finding: this pull request's number\n"
                       "Agent: Dotterel\n"), number=653, phase=653, finding=653)
    fixtures = dict(claim("Task: fonts\nFiles: `tests/font/`\nPhase and finding: this pull request's number\nAgent: Virel\n"),
                    number=652, phase=652, finding=652)
    two_fonts = dict(claim("Task: other\nFiles: `tests/font/a.woff`, `tests/font/b.woff`\nPhase and finding: this pull request's number\n"
                           "Agent: Heron\n"), number=660, phase=660, finding=660)
    whole_and_made = dict(claim("Task: other\nFiles: `src/render/`\nPhase and finding: this pull request's number\nAgent: Heron\n",
                                changed=("src/render/Woff.cpp",)), number=661, phase=661, finding=661)
    twice = table.replace("\n\n## After\n", "\n| **Dates have two names** since Phase 566: the older text. | `src/a.cpp` | §1 | Go on. |\n\n## After\n")
    filed_row = table.replace(
        "| **Slots are properties**: names that begin with `%`. | `src/b.cpp` | §2 | Move them. |",
        "| **Slots are properties** ([task](docs/tasks/slots.md)) | | | |")
    struck_elsewhere = filed_row.replace(
        "| **Slots are properties** ([task](docs/tasks/slots.md)) | | | |",
        "| ~~**Slots are properties**~~ **Done in Phase 609** "
        "([phase](docs/phases/609-slots.md), [finding](docs/findings/609-slots.md)) "
        "([task](docs/tasks/slots.md)) | | | |")
    finished = table.replace("| **Slots are properties**: names that begin with `%`.",
                             "| ~~**Slots are properties**: names that begin with `%`.~~ **Done in Phase 609** "
                             "([phase](docs/phases/609-slots.md)).")
    done_rows = finished.split("\n")
    moved = [line for line in done_rows if "Slots are properties" not in line]
    in_archive = ["# Tasks that are done", "", next(line for line in done_rows if "Slots are properties" in line)]
    done_body = ("Task: AGENTS.md Open tasks — “Slots are properties”: move them all\nFiles: `src/b.cpp`\n"
                 "Phase and finding: this pull request's number\nAgent: Avocet\n")
    late = dict(claim(done_body), number=655, phase=655, finding=655)
    late_begun = dict(claim(done_body, changed=("src/b.cpp",)), number=655, phase=655, finding=655)
    beside = dict(claim("Task: Dates have two names: the other one (found under \"Slots are properties\")\nFiles: `src/a.cpp`\n"
                        "Phase and finding: this pull request's number\nAgent: Heron\n"), number=656, phase=656, finding=656)
    nobody = Main({1}, {1}, {1}, {1}, 1, 1)
    def wrote(body: str, when: str) -> dict:
        return {"body": body, "created_at": when}

    cases += [
        ("`merge N` runs the checks that read documents itself while no run on the head has ended",
         [asks_early("running"), asks_early("none"), asks_early("failed"), asks_early("passed"), asks_early("short"),
          asks_early("running", landing=True)], [True, True, False, False, False, False]),
        ("...and not while a run is going that has passed them already (#659)",
         [asks_early("running", documents_passed=True), asks_early("running", documents_passed=False)], [False, True]),
        ("...what they found is a refusal for each, and a word on what CI will say",
         [(kind, text[:44]) for kind, text in early_lines(["check_suites.py fails: a.cpp: an `#include`"], "the head commit abc1234")],
         [("no", "on the head commit abc1234: check_suites.py "), ("note", "CI's `Documentation shape` runs the same che")]),
        ("...ok when they pass, and a remark when the tree could not be checked out here",
         [[(kind, text[:40]) for kind, text in early_lines([], "the head commit abc1234")],
          [(kind, text[:40]) for kind, text in early_lines(["could not check out abc1234: no space"], "the head commit abc1234")]],
         [[("ok", "on the head commit abc1234, the checks t")], [("note", "the checks that read documents were not ")]]),
        ("of a check that failed, the first line with FAIL says why",
         telling_lines("  ok    a\n  FAIL  AGENTS.md: a row is gone\n  FAIL  another\ncheck_docs: 2 failure(s)\n"),
         ["FAIL  AGENTS.md: a row is gone"]),
        ("...of one that lists what is wrong under a line NO, each of those",
         telling_lines("  ok    a\n  NO    2 thing(s) wrong with where the suites are:\n        a.cpp: 6 `TEST(name) {`\n"
                       "        a.cpp: an `#include`\n"), ["a.cpp: 6 `TEST(name) {`", "a.cpp: an `#include`"]),
        ("...four of them at most, and how many more",
         telling_lines("  NO    6 thing(s) wrong:\n" + "".join(f"        {i}.cpp: x\n" for i in range(6))),
         ["0.cpp: x", "1.cpp: x", "2.cpp: x", "3.cpp: x", "and 2 more"]),
        ("...and of any other its last line",
         [telling_lines("Traceback\n  File x\nValueError: no\n"), telling_lines(""), telling_lines("NO  it is not so\n")],
         [["ValueError: no"], ["no output"], ["NO  it is not so"]]),
    ]
    on_655 = [wrote("Avocet: the claim is open.", "2026-12-01T20:19:10Z"),
              wrote("Lander: **this task is done on `main`.**\n\n#642 landed it.", "2026-12-01T20:20:21Z")]
    cases += [
        ("what another wrote on a pull request after its agent's last word there is shown, on one line",
         written_since(on_655, "Avocet"), ["2026-12-01 20:20 UTC: Lander: **this task is done on `main`.** #642 landed it."]),
        ("...until its agent has written after it", written_since(on_655 + [wrote("Avocet: read.", "2026-12-01T20:41:00Z")], "Avocet"), []),
        ("...a pull request that names no agent is shown every comment", len(written_since(on_655, None)), 2),
        ("...a long one is cut", written_since([wrote("x " * 200, "2026-12-01T20:20:21Z")], "Avocet", width=10),
         ["2026-12-01 20:20 UTC: x x x x x  ..."]),
        ("...and of many the last three are shown",
         [line[:21] for line in written_since([wrote(f"Vega: {i}", f"2026-12-01T20:2{i}:00Z") for i in range(5)], "Avocet")],
         ["2026-12-01 20:22 UTC:", "2026-12-01 20:23 UTC:", "2026-12-01 20:24 UTC:"]),
        ("a claim of a task whose row is struck through on main is refused, and told the phase",
         [(blocking, text[:66]) for blocking, text in claim_problems(late, [], nobody, lambda name: True, done_rows)],
         [(True, 'its task is done on `main`: the row "Slots are properties" is stru')]),
        ("...and so is one whose row the landing session has moved to docs/tasks-done.md",
         [(blocking, text[:66]) for blocking, text in claim_problems(late, [], nobody, lambda name: True, moved, in_archive)],
         [(True, 'its task is done on `main`: the row "Slots are properties" is stru')]),
        ("...a row that is open is nobody's refusal", claim_problems(late, [], nobody, lambda name: True, table.split("\n"), []), []),
        ("...a line that names an open row beside the finished one gets a remark",
         claim_problems(beside, [], nobody, lambda name: True, done_rows),
         [(False, 'the row "Slots are properties", which your `Task:` line names, is done in Phase 609 on `main`. The line names an '
                  "open row too: make sure that one is your task")]),
        ("...with work pushed as without",
         [(blocking, text[:66]) for blocking, text in claim_problems(late_begun, [], nobody, lambda name: True, done_rows)],
         [(True, 'its task is done on `main`: the row "Slots are properties" is stru')]),
        ("...and `merge N` is told the same, of the table and of the file of finished rows",
         [[blocking for blocking, text in done_task_problems(late_begun, done_rows, [])],
          [blocking for blocking, text in done_task_problems(late_begun, moved, in_archive)],
          [blocking for blocking, text in done_task_problems(beside, done_rows, [])],
          done_task_problems(late_begun, table.split("\n"), []), done_task_problems(late_begun, [], [])],
         [[True], [True], [False], [], []]),
        ("...and the pull request that finished the row is not told so",
         claim_problems(dict(late, number=609, phase=609, finding=609), [], nobody, lambda name: True, done_rows), []),
        ("the rows a line names that are done, with their phases, and whether an open one is named too",
         [done_on_main("Slots are properties: all", done_rows, in_archive), done_on_main("Slots are properties: all", moved, in_archive),
          done_on_main(None, done_rows, in_archive), done_on_main("a row", done_rows, in_archive),
          done_on_main("Dates have two names, and Slots are properties", done_rows, [])],
         [([("Slots are properties", "609")], False), ([("Slots are properties", "609")], False), ([], False), ([], False),
          ([("Slots are properties", "609")], True)]),
        ("a row struck for a phase another pull request landed is not that pull request's to change (#1562)",
         rows_of_others(filed_row, struck_elsewhere, 700, {609}), []),
        ("...but a strike that names a phase `main` has no write-up for is a change to the row",
         [text.split(": where")[0] for text in rows_of_others(filed_row, struck_elsewhere, 700, {608})],
         ['the row "Slots are properties" of "Open tasks" is changed and does not name Phase 700']),
        ("...and a strike that also changes a cell of the row is a change to it",
         len(rows_of_others(filed_row, struck_elsewhere.replace("| | | |", "| `src/z.cpp` | | |"), 700, {609})), 1),
        ("a strike and nothing else, undone: the row `main` has, word for word",
         [struck_only(filed_row.split("\n")[7], struck_elsewhere.split("\n")[7]),
          struck_only(filed_row.split("\n")[7], struck_elsewhere.split("\n")[7].replace("Phase 609", "Phases 609 and 700")),   # a strike may name two
          struck_only(filed_row.split("\n")[7], struck_elsewhere.split("\n")[7].replace("| | | |", "| `src/z.cpp` | | |"))],
         [(True, [609]), (True, [609, 700]), (False, [609])]),
        ("a pull request that changes no row changes none of the others'", rows_of_others(table, table, 609), []),
        ("its own row, struck through and with its phase, is its own", rows_of_others(table, finished, 609), []),
        ("a number replaced through the whole file changes another task's row",
         [text.split(": where")[0] for text in rows_of_others(table, finished.replace("608", "609"), 609)],
         ['the row "Dates have two names" of "Open tasks" is changed and does not name Phase 609']),
        ("and what it says shows the place", ["607 → 608/634" in text and "607 → 609/634" in text
                                              for text in rows_of_others(table, renamed, 609)], [True]),
        ("the bare number in a count does not make the row its own", len(rows_of_others(table, renamed, 609)), 1),
        ("a row that names the phase among others is its own",
         rows_of_others(table, table.replace("**Still open:** ellipses.", "Ellipses since Phases 412, 475 and 609."), 609), []),
        ("its own row without its phase is asked for the phase",
         ["name Phase 609 in it" in text
          for text in rows_of_others(table, table.replace("**Still open:** ellipses.", "Ellipses are done."), 609)], [True]),
        ("a link to its write-up makes the row its own",
         rows_of_others(table, table.replace("Go on. |\n\n## After", "See [the finding](docs/findings/609-x.md). |\n\n## After"), 609), []),
        ("a row that is gone is not this check's", rows_of_others(table, table.replace(table.split("\n")[7] + "\n", ""), 609), []),
        ("a pull request that names a row and changes no row and no file of docs/tasks/ is told so (#725)",
         task_left_as_it_was("The network fuzzer is not yet a make target or a sanitizer-run part", filed_table,
                             ["Makefile", ".github/workflows/ci.yml"]),
         ["its `Task:` line names the row **The network fuzzer is not yet a make target or a sanitizer-run part**, and it "
          "changes neither AGENTS.md nor a file of docs/tasks/: when it lands, `main` goes on saying of this task what it "
          "said before. A pull request rewrites its task to what is left, in "
          "`docs/tasks/688-wire-fuzz-network-into-make-and-ci.md`: what this pull request did, with the link to its "
          "write-up, and what is still open. When nothing is left, strike the row's title through and say where it was "
          "done (AGENTS.md, \"The files every pull request changes\", point 5)"]),
        ("...and of a row that still has its text, that the row is the place (#565)",
         [text[text.index("what is left, in "):text.index(". When nothing")]
          for text in task_left_as_it_was("AGENTS.md \"Open tasks\", AVIF, still: an AV1 intra-frame decoder.", filed_table,
                                          ["src/render/Av1Decoder.cpp", "Makefile"])],
         ["what is left, in its row of the table, which still has its text: what is left of it"]),
        ("...one that changes its task's file is not",
         task_left_as_it_was("The network fuzzer is not yet a make target or a sanitizer-run part", filed_table,
                             ["Makefile", "docs/tasks/688-wire-fuzz-network-into-make-and-ci.md"]), []),
        ("...nor one that changes AGENTS.md, or writes a task's file of its own",
         [task_left_as_it_was("AVIF, still: an AV1 intra-frame decoder. (the tile syntax)", filed_table, changed)
          for changed in (["src/a.cpp", "AGENTS.md"], ["src/a.cpp", "docs/tasks/740-what-the-tiles-left.md"])], [[], []]),
        ("...nor one whose line names no row, or a row that is struck through on main",
         [task_left_as_it_was(line, filed_table, ["src/a.cpp"])
          for line in ("not a row of the table: the measured figures are stale", "Slots are properties: the rest", None)],
         [[], [], []]),
        ("...and when GitHub does not show every file, nothing is said",
         task_left_as_it_was("The network fuzzer is not yet a make target or a sanitizer-run part", filed_table, None), []),
        ("...a line that names the task by its file's path is asked as well (#738)",
         [text[:text.index(", and it changes")] for text in
          task_left_as_it_was("docs/tasks/688-wire-fuzz-network-into-make-and-ci.md, the piece this takes: the make target",
                              filed_table, ["tests/suites/738-the-render-png-contract.cpp"])],
         ["its `Task:` line names the row **The network fuzzer is not yet a make target or a sanitizer-run part**"]),
        ("a finished pull request that names a phase and a finding and has neither file is told so (#737)",
         write_up_missing(737, 737, 737, ["src/layout/FloatTableLayout.cpp", "docs/tasks/pixels-are-measured-since-phase-120.md",
                                          "tests/suites/737-collapsed-table-row-group-border-origin.cpp"]),
         ["its third line says Phase 737 and finding 737, and it has neither `docs/phases/737-a-few-words.md` nor "
          "`docs/findings/737-a-few-words.md`: the write-up is a part of done (AGENTS.md, \"What done means\": what was wrong, "
          "what changed, how it was verified, with a command anyone can run and the number it prints, and what is still open), "
          "and it cannot come afterwards, since a file under this number is added by #737 alone. A change that is no phase "
          "says so in its third line (`No phase, no finding: why`)"]),
        ("...one that has the phase and not the finding is told of the finding (#696)",
         [text[:text.index(":")] for text in write_up_missing(696, 696, 696, ["docs/phases/696-a-row.md", "src/a.cpp"])],
         ["its third line says finding 696, and it has no `docs/findings/696-a-few-words.md`"]),
        ("...one that has both is not, nor one that takes no numbers",
         [write_up_missing(736, 736, 736, ["docs/findings/736-edges.md", "docs/phases/736-edges.md", "src/a.cpp"]),
          write_up_missing(725, None, None, ["Makefile"])], [[], []]),
        ("...a file of another number, or of another folder, is not its write-up",
         [len(write_up_missing(737, 737, 737, changed)) for changed in
          (["docs/phases/7370-x.md", "docs/findings/73-x.md"], ["tests/suites/737-x.cpp", "docs/tasks/737-x.md"])], [1, 1]),
        ("...and when GitHub does not show every file, nothing is said", write_up_missing(737, 737, 737, None), []),
        ("a file with no table has no rows to change", rows_of_others("# Rules\n", "# Other rules\n", 609), []),
        ("two `Task:` lines that name one row name the same task, however each quotes it",
         same_task("Slots are properties: names that begin with a percent sign (docs/tasks/slots.md): all of it",
                   "AGENTS.md row 21 — \"Slots are properties\" (found in Phase 617): the shortcut", rows_table), ["Slots are properties"]),
        ("...and two that name two rows do not",
         same_task("Slots are properties: all of it", "Dates have two names: the other one", rows_table), []),
        ("a line that names no row is the same task as nothing", same_task("a row", "a row", rows_table), []),
        ("the later of two claims of one task is told to read the first, and it is a remark",
         [(blocking, text[:62]) for blocking, text in claim_problems(later, [first], Main({1}, {1}, {1}, {1}, 1, 1), lambda name: True, rows_table)
          if "same task" in text],
         [(False, '#629 (Virel), opened FIRST, names the same task, "Slots are pr')]),
        ("...the first of the two is told that the other gives way",
         [text[:46] for blocking, text in claim_problems(first, [later], Main({1}, {1}, {1}, {1}, 1, 1), lambda name: True, rows_table)
          if "same task" in text],
         ["#632 (Heron), opened later, names the same tas"]),
        ("an earlier pull request that changes a file of this one's is named with its task, in its own words",
         [text for blocking, text in claim_problems(twin, [clone], Main({1}, {1}, {1}, {1}, 1, 1), lambda name: True, rows_table)
          if "opened" in text],
         ['#642, opened first, changes src/js/BuiltinsObject.cpp too. Its task (Virel): "Same-agent structuredClone detaches '
          'transfers before serialization". If that is the piece of work you mean, #642 has it: take another '
          "(`python3 tools/tasks.py`), under this pull request's number, with a new title and `Task:` line. If yours is another, "
          "go on, and change no more of it than the task needs: if #642 lands first and the two no longer merge, merge `main` "
          "into this one"]),
        ("...which the earlier one is not asked to read: the later one gives way",
         [text for blocking, text in claim_problems(clone, [twin], Main({1}, {1}, {1}, {1}, 1, 1), lambda name: True, rows_table)
          if "opened" in text],
         ["#643, opened later, names or changes src/js/BuiltinsObject.cpp too: it is the one that gives way"]),
        ("...its task is not said twice where the two name one row",
         [text[:44] for blocking, text in claim_problems(later, [dict(first, files=later["files"])], Main({1}, {1}, {1}, {1}, 1, 1),
                                                         lambda name: True, rows_table) if "opened" in text],
         ["#629 (Virel), opened FIRST, names the same t", "#629, opened first, changes src/b.cpp too. G"]),
        ("...and one whose text has no `Task:` line is named as before",
         [text[:66] for blocking, text in claim_problems(twin, [dict(clone, task=None)], Main({1}, {1}, {1}, {1}, 1, 1),
                                                         lambda name: True, rows_table) if "opened" in text],
         ["#642, opened first, changes src/js/BuiltinsObject.cpp too. Go on, "]),
        ("a file that an earlier pull request makes in a directory this one names whole is not made twice: a remark",
         [(blocking, text[:100]) for blocking, text in claim_problems(whole, [woff], Main({1}, {1}, {1}, {1}, 1, 1), in_render)],
         [(False, "#652, opened first, makes src/render/Woff.cpp (not on `main`) in `src/render/`, which your `Files:` "),
          (False, '#652, opened first, changes src/render/Paint.cpp too. Its task (Virel): "fonts". If that is the piec')]),
        ("...nor is one that this one makes in a directory the earlier one names whole",
         claim_problems(two_fonts, [fixtures], Main({1}, {1}, {1}, {1}, 1, 1), in_render),
         [(False, "#652, opened first, names `tests/font/` whole in its `Files:` line, and tests/font/a.woff, tests/font/b.woff of yours "
                  "(not on `main`) are in it. No file is made twice unless #652 makes one of that name: look "
                  "(`gh pr diff 652 --name-only`), and go on")]),
        ("...and a file that both make is refused still, whatever directory is named with it",
         [(blocking, text[:60]) for blocking, text in claim_problems(whole_and_made, [woff], Main({1}, {1}, {1}, {1}, 1, 1), in_render)
          if blocking],
         [(True, "#652 had src/render/Woff.cpp first, and `main` has no such f")]),
        ("...and without the table nothing is said of tasks",
         [text for blocking, text in claim_problems(later, [first], Main({1}, {1}, {1}, {1}, 1, 1), lambda name: True) if "same task" in text], []),
        ("the second of two rows with one title is looked at too",
         [text.split(": where")[0] for text in rows_of_others(twice, twice.replace("the older text", "the older text, cut"), 609)],
         ['the row "Dates have two names" of "Open tasks" is changed and does not name Phase 609']),
        ("...and the first of them changed alone is told once",
         len(rows_of_others(twice, twice.replace("one gained.", "two gained."), 609)), 1),
        ("a text names a pull request by its phase, its finding, its number or its write-up",
         [bool(own_words(609).search(text)) for text in ("Done in Phase 609.", "Phases 412, 475 and 609", "finding 609", "see #609",
                                                         "[phase](docs/phases/609-slots.md)")], [True] * 5),
        ("...and not by a count, nor by a longer number",
         [bool(own_words(609).search(text)) for text in ("607 → 609/634", "Phase 6090", "#6091", "docs/tasks/609-x.md")], [False] * 4),
    ]

    failed = 0
    for name, got, wanted in cases:
        ok = got == wanted
        failed += not ok
        print(f"  [{'ok  ' if ok else 'FAIL'}] {name}")
        if not ok:
            print(f"         wanted {wanted!r}")
            print(f"         got    {got!r}")
    print(f"\n{len(cases) - failed}/{len(cases)} pass")
    return 1 if failed else 0


def main() -> int:
    arguments = sys.argv[1:]
    if not arguments:
        return show_claims()
    if arguments == ["--self-test"]:
        return self_test()
    landing = "--landing" in arguments
    arguments = [argument for argument in arguments if argument != "--landing"]
    if landing and os.environ.get("CHECK_PR_LANDING") != "1":
        # Since 10 December 2026 `--landing` is the one way to be told
        # "ready: gh pr merge N", and it is a landing session's
        # (tools/watch/watch.sh sets CHECK_PR_LANDING, as for `watch --beat`).
        print(f"--landing is a landing session's, asked by tools/watch/watch.sh about a pull request of its lot: "
              f"{NOBODY_MERGES}. Ask without it: python3 tools/ci/check_pr.py merge N", file=sys.stderr)
        return 2
    if len(arguments) == 2 and arguments[0] in ("claim", "merge") and arguments[1].lstrip("#").isdigit():
        number = int(arguments[1].lstrip("#"))
        return check_claim(number) if arguments[0] == "claim" else check_merge(number, landing)
    if arguments[:1] == ["landed"] and len(arguments) in (2, 4) and arguments[1].lstrip("#").isdigit():
        wait = 240
        if len(arguments) == 4:
            if arguments[2] != "--wait" or not arguments[3].isdigit():
                print(__doc__.strip(), file=sys.stderr)
                return 2
            wait = int(arguments[3])
        return check_landed(int(arguments[1].lstrip("#")), wait)
    if len(arguments) == 3 and arguments[0] == "rows" and arguments[1].lstrip("#").isdigit():
        # For the landing session's tools (`takeable` in tools/watch/watch.sh):
        # what #N at HEAD changes of other tasks' rows, one to a line. No
        # question is asked of GitHub: HEAD and origin/main are in the clone.
        problems = others_rows(int(arguments[1].lstrip("#")), arguments[2],
                               git("rev-parse", "--verify", "--quiet", "origin/main").stdout.strip())
        print("\n".join(problems), end="\n" if problems else "")
        return 1 if problems else 0
    if arguments == ["watch"]:
        return show_watch()
    if arguments == ["numbers"]:
        return show_number_clashes()
    if arguments[:1] == ["watch"] and len(arguments) in (3, 5) and arguments[1] in ("--beat", "--off"):
        name = "Lander"
        if len(arguments) == 5:
            if arguments[3] != "--name" or not re.fullmatch(r"\w+", arguments[4]):
                print(__doc__.strip(), file=sys.stderr)
                return 2
            name = arguments[4]
        return beat(arguments[2], name) if arguments[1] == "--beat" else watch_off(arguments[2], name)
    print(__doc__.strip(), file=sys.stderr)
    return 2


if __name__ == "__main__":
    sys.exit(main())
