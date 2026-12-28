#!/usr/bin/env python3
"""The rows of "Open tasks" in AGENTS.md, and the empty row between them.

Git merges two changes to one file only when a line that neither of them
changed stands between the two. A row of the table "Open tasks" is one line,
so two pull requests that each rewrote a row were in conflict whenever their
rows touched, and so were one that rewrote a row and one that added a row
under it. In the watch of the evening of 23 November that held up six of the
twenty-one pull requests that landed (#261, #281, #292, #293, #296, #298):
each was finished and green, and went round CI again, or waited for the end
of the watch, for one line of this table.

So an empty row stands between every two rows:

    | **A task** ... | files | described in | note |
    | | | | |
    | **The next task** ... | files | described in | note |

A pull request that rewrites its row changes one line, and the lines above
and below it are empty rows that nobody changes. A new row goes directly
under the row of the task it came from, as two lines, an empty row and then
the new row:

    | **A task** ... | files | described in | note |
    | | | | |                                          <- new
    | **What this task found** ... | ... | ... | ... |  <- new
    | | | | |
    | **The next task** ... | files | described in | note |

That place belongs to one pull request, as its task does, and the empty row
that was there still stands between the new row and the next task.

    check_rows.py                  rows that touch, as a note (exit 0)
    check_rows.py --write          put an empty row where two rows touch, but
                                   not beside a row that an open pull request
                                   holds: one it changed or put something
                                   next to, or one its `Task:` line names. An
                                   empty row put there would be a change that
                                   touches theirs, and would put that pull
                                   request in conflict once. (`--write --open`
                                   is the same.) The landing session runs
                                   this at the end of a watch; nobody else
                                   needs to. On 24 November a pull request
                                   that had put eleven empty rows in by hand
                                   was in conflict with two others for it.
    check_rows.py --write --except N[,N...]
                                   the same, but those pull requests hold
                                   nothing: the ones the landing session's
                                   branch carries, whose changes reach main
                                   through that branch alone. (Not the ones
                                   that are merged as they are: their rows
                                   are in the tree it writes to, and reach
                                   main by their own merge as well, and a
                                   change beside one was a conflict between
                                   the two on 29 November 2026.)
    check_rows.py --write --keep-clear-of REF [REF ...]
                                   the same, with the REFs in place of the
                                   open pull requests
    check_rows.py --move-done      move the rows whose task is finished (a
                                   struck-through title) out of the table,
                                   to docs/tasks-done.md, each as it stands;
                                   `--except` and `--keep-clear-of` as above.
                                   The table is for what is open: on 29
                                   November 2026 29 of its 101 rows were
                                   finished, 54 KB of AGENTS.md. A row goes
                                   only when no open pull request holds it
                                   or the row above or below it, since the
                                   empty row that goes with it stood beside
                                   one of those; the others wait for a later
                                   watch. The landing session runs this at
                                   the end of a watch, before `--write`.
    check_rows.py --split          move the text of each row into a file of
                                   its own, docs/tasks/NAME.md, and leave the
                                   row as its title and a link to that file;
                                   `--except` and `--keep-clear-of` as above.
                                   On 30 November 2026 AGENTS.md was 389 KB
                                   and 270 of them were these rows, 82 of
                                   them, the longest 18 KB: more than the
                                   256 KB a reader of files gives back whole,
                                   so an agent that read the file had its
                                   head and its tail and not its middle. A
                                   row is one line of a table, and a task's
                                   text is paragraphs: in a file two pull
                                   requests can change two of them. A row
                                   stays as it is while an open pull request
                                   holds it or a row that touches it: that
                                   pull request is rewriting the line. The
                                   landing session runs this at the end of a
                                   watch, after `--move-done`.
    check_rows.py --unsplit NAME   print the row a file of docs/tasks/ was
                                   made from, to the letter: what `--split`
                                   did can be read back
    check_rows.py --self-test
"""

from __future__ import annotations

import json
import re
import subprocess
import sys
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent
DOCUMENT = "AGENTS.md"
HEADING = "## Open tasks"
EMPTY_ROW = "| | | | |"
ARCHIVE = "docs/tasks-done.md"
ARCHIVE_HEAD = """# Tasks that are done

Rows of the table "Open tasks" of `AGENTS.md` whose task is finished,
each as it stood in the table when it was moved here; the newest are at
the end. The pull request that finishes a task strikes the title of its
row through, and the landing session moves the row here at the end of a
watch (`python3 tools/ci/check_rows.py --move-done`). Nobody edits this
file by hand, and nobody needs to read it: `python3 tools/tasks.py
--done` lists these rows, and `python3 tools/tasks.py WORD ...` finds
one here as it does in the table.

| Task | Files | Described in | Note |
| :--- | :--- | :--- | :--- |
"""

TASKS = "docs/tasks"
#: What a row may weigh once its text is in a file: its title, the link, and
#: the words that say it is done, with their two links.
ROW_LIMIT = 700
CELLS = ("Task", "Files", "Described in", "Note")
_FILE = re.compile(r"\(\[task\]\((" + TASKS + r"/[A-Za-z0-9._-]+\.md)\)\)")

_EMPTY = re.compile(r"^\|(\s*\|)+\s*$")
_DELIMITER = re.compile(r"^\|(\s*:?-{3,}:?\s*\|)+\s*$")
_HUNK = re.compile(r"^@@ -(\d+)(?:,(\d+))? \+\d+(?:,\d+)? @@")
_TITLE = re.compile(r"^\|\s*(?:~~)?\*\*(.+?)\*\*")
_TASK = re.compile(r"(?m)^Task:\s*(.+)$")


def is_empty_row(line: str) -> bool:
    return bool(_EMPTY.match(line))


def table_span(lines: list[str]) -> tuple[int, int] | None:
    """The first row and the line after the last one of the table under the
    heading, the header and delimiter rows left out. None when there is none."""
    try:
        at = next(i for i, line in enumerate(lines) if line.strip() == HEADING)
    except StopIteration:
        return None
    i = at + 1
    while i < len(lines) and not lines[i].startswith("|"):
        if lines[i].startswith("## "):
            return None
        i += 1
    if i + 1 >= len(lines) or not _DELIMITER.match(lines[i + 1]):
        return None
    first = i + 2
    end = first
    while end < len(lines) and lines[end].startswith("|"):
        end += 1
    return first, end


def breaks(lines: list[str]) -> list[int]:
    """Indexes of the blank lines that cut the table in two: blank lines
    under the last row with a row under them. Markdown ends a table at a
    blank line, so the rows under one are shown as a paragraph of pipes, and
    no tool that reads the table sees them. (One had stood in the middle of
    this table, with 23 rows under it, until 24 November 2026. The same day
    two stood there together, with 29 rows under them, and this function,
    which looked for one blank line with a row right under it, saw neither
    and said nothing: it counted 43 rows where there were 72.)"""
    span = table_span(lines)
    found = []
    while span is not None:
        end = span[1]
        under = end
        while under < len(lines) and lines[under].strip() == "":
            under += 1
        if under > end and under < len(lines) and lines[under].startswith("|") \
                and not (under + 1 < len(lines) and _DELIMITER.match(lines[under + 1])):
            found.extend(range(end + len(found), under + len(found)))
            lines = lines[:end] + lines[under:]
            span = table_span(lines)
        else:
            break
    return found


def mended(lines: list[str]) -> tuple[list[str], int]:
    """The lines without the blank lines that cut the table, and how many."""
    cut = breaks(lines)
    return [line for i, line in enumerate(lines) if i not in set(cut)], len(cut)


def touching(lines: list[str]) -> list[int]:
    """Indexes of the rows that have another row directly under them. The
    last row of the table has nothing under it and is never one of them."""
    span = table_span(lines)
    if span is None:
        return []
    first, end = span
    return [
        i for i in range(first, end - 1)
        if not is_empty_row(lines[i]) and not is_empty_row(lines[i + 1])
    ]


def separated(lines: list[str], keep_clear: set[int] | None = None) -> tuple[list[str], int, int]:
    """The lines with an empty row between every two rows that touched, how
    many were put in, and how many places were left alone because the row
    above or the row below is in `keep_clear`."""
    keep_clear = keep_clear or set()
    todo = set(touching(lines))
    out: list[str] = []
    added = left = 0
    for i, line in enumerate(lines):
        out.append(line)
        if i not in todo:
            continue
        if i in keep_clear or i + 1 in keep_clear:
            left += 1
        else:
            out.append(EMPTY_ROW)
            added += 1
    return out, added, left


def is_done_row(line: str) -> bool:
    """A row whose task is finished: its title is struck through."""
    return bool(re.match(r"^\|\s*~~", line))


def retired(lines: list[str], held: set[int] | None = None) -> tuple[list[str], list[str], int]:
    """The lines without the finished rows that can go, those rows in the
    order they stood in, and how many finished rows stay because the row
    itself, the row above it or the row below it is in `held`.

    With a row goes one of the two empty rows it stood between (the one
    under it; the one above it when it was the last row of the table), so
    that one empty row is left between its neighbours. That empty row stood
    beside a neighbour, and git takes a change beside a line for a change
    that touches it: hence a row stays while a pull request holds either
    neighbour. Where the row did not stand between two empty rows, none
    goes: `--write` deals with rows that touch.
    """
    span = table_span(lines)
    if span is None:
        return lines, [], 0
    first, end = span
    held = held or set()
    rows = [i for i in range(first, end) if not is_empty_row(lines[i])]
    going: list[int] = []
    left = 0
    for place, i in enumerate(rows):
        if not is_done_row(lines[i]):
            continue
        if {rows[j] for j in (place - 1, place, place + 1) if 0 <= j < len(rows)} & held:
            left += 1
        else:
            going.append(i)
    gone: set[int] = set()
    for i in going:
        gone.add(i)
        above = next((j for j in range(i - 1, first - 1, -1) if j not in gone), None)
        below = next((j for j in range(i + 1, end) if j not in gone), None)
        empty_above = above is not None and is_empty_row(lines[above])
        empty_below = below is not None and is_empty_row(lines[below])
        if empty_below and (empty_above or above is None):
            gone.add(below)
        elif empty_above and below is None:
            gone.add(above)
    return [line for i, line in enumerate(lines) if i not in gone], [lines[i] for i in going], left


def archived(text: str, rows: list[str]) -> tuple[str, int]:
    """The text of the file of finished rows with `rows` at its end, and how
    many of them were put there: a row that stands in it already, to the
    letter, is not put there twice."""
    text = text or ARCHIVE_HEAD
    there = set(text.split("\n"))
    new = [row for row in rows if row not in there]
    if not new:
        return text, 0
    return text.rstrip("\n") + "\n" + "\n".join(new) + "\n", len(new)


def title_of(row: str) -> str | None:
    found = _TITLE.match(row)
    return found.group(1).strip() if found else None


def cells_of(line: str) -> list[str]:
    """The cells of one row. A `|` inside a code span, or after a backslash,
    is text. (tools/tasks.py reads a row the same way.)"""
    out, cell, in_code, i = [], [], False, 0
    while i < len(line):
        ch = line[i]
        if ch == "\\" and i + 1 < len(line) and line[i + 1] == "|":
            cell.append("\\|")
            i += 2
            continue
        if ch == "`":
            in_code = not in_code
        if ch == "|" and not in_code:
            out.append("".join(cell).strip())
            cell = []
        else:
            cell.append(ch)
        i += 1
    out.append("".join(cell).strip())
    return out[1:-1] if len(out) >= 2 else out


def task_file(row: str) -> str | None:
    """The file a row's text is in, when it has been moved to one: the row
    says `([task](docs/tasks/NAME.md))`."""
    found = _FILE.search(row)
    return found.group(1) if found else None


def name_for(title: str, taken: set[str]) -> str:
    """A file name for a task: the words of its title, small, with dashes,
    60 letters at most, and a number at the end when the name is taken."""
    words = re.sub(r"[^a-z0-9]+", "-", plain(title)).strip("-") or "task"
    if len(words) > 60:
        words = words[:60].rsplit("-", 1)[0]
    name, n = words, 1
    while f"{name}.md" in taken:
        n += 1
        name = f"{words}-{n}"
    return f"{name}.md"


def paragraphs(cell: str) -> list[str]:
    """A cell as paragraphs: cut where a sentence has ended and the next one
    begins in bold (`... landed. **Still open:** ...`), outside a code span.
    The space at the cut is all that goes: the paragraphs joined by one space
    are the cell again."""
    out, start, in_code = [], 0, False
    for i, ch in enumerate(cell):
        if ch == "`":
            in_code = not in_code
        elif (ch == " " and not in_code and i >= 1 and cell[i - 1] == "." and cell.startswith("**", i + 1)
              and i + 3 < len(cell) and not cell[i + 3].isspace() and i > start):
            out.append(cell[start:i])
            start = i + 1
    out.append(cell[start:])
    return out


def as_file(row: str) -> str | None:
    """The text of the file for a row: its title as a heading, the first cell
    as paragraphs, and each other cell under its name. None for a row that
    is not four cells with a title in bold: such a row is left as it is."""
    title, parts = title_of(row), cells_of(row)
    if title is None or len(parts) != 4 or any(part.startswith("## ") for part in parts):
        return None
    out = [f"# {title}", ""]
    for paragraph in paragraphs(parts[0]):
        out += [paragraph, ""]
    for name, part in zip(CELLS[1:], parts[1:]):
        if part:
            out += [f"## {name}", "", part, ""]
    return "\n".join(out)


def as_row(text: str) -> str | None:
    """The row a file was made from: `as_file` read back. It is the row to
    the letter, written `| a | b | c | d |`: one space on each side of a
    bar, which is all a row written `a.| b` or `| |` loses."""
    lines = text.split("\n")
    if not lines or not lines[0].startswith("# "):
        return None
    parts: dict[str, list[str]] = {name: [] for name in CELLS}
    name = CELLS[0]
    for line in lines[1:]:
        if line.startswith("## ") and line[3:] in CELLS[1:]:
            name = line[3:]
        elif line.strip():
            parts[name].append(line)
    return "| " + " | ".join(" ".join(parts[name]) for name in CELLS) + " |"


def short_row(row: str, path: str) -> str:
    """The row that stays in the table: its title, struck through when the
    row's is, and where its text is."""
    mark = "~~" if is_done_row(row) else ""
    return f"| {mark}**{title_of(row)}**{mark} ([task]({path})) | | | |"


def split(lines: list[str], held: set[int] | None = None,
          taken: set[str] | None = None) -> tuple[list[str], dict[str, str], int, list[int]]:
    """The lines with each row's text moved out, the files to write (path:
    text), how many rows stay because a pull request holds them or a row
    that touches them, and the rows that stay because they could not be read
    as four cells (a bar in their text that is not in a code span and has no
    backslash before it: the landing session mends such a row by hand when
    no pull request holds it).

    A row that has its file already, a finished row (`--move-done` takes
    those, whole) and an empty row are not looked at.
    """
    span = table_span(lines)
    if span is None:
        return lines, {}, 0, []
    first, end = span
    held, taken = held or set(), set(taken or ())
    out, files, left, odd = list(lines), {}, 0, []
    for i in range(first, end):
        row = lines[i]
        if is_empty_row(row) or is_done_row(row) or task_file(row):
            continue
        beside = {j for j in (i - 1, i + 1) if first <= j < end and not is_empty_row(lines[j])}
        if i in held or beside & held:
            left += 1
            continue
        text = as_file(row)
        if text is None or as_row(text) != "| " + " | ".join(cells_of(row)) + " |":
            odd.append(i)
            continue
        name = name_for(title_of(row) or "", taken)
        taken.add(name)
        files[f"{TASKS}/{name}"] = text
        out[i] = short_row(row, f"{TASKS}/{name}")
    return out, files, left, odd


def plain(text: str) -> str:
    """Words only: no backticks, quotes, asterisks or tildes, one space
    between words, small letters."""
    return " ".join(re.sub(r"[`'\"‘’“”*~]", "", text).lower().split()).rstrip(".")


def rows_named(tasks: list[str], lines: list[str], heading=None) -> set[int]:
    """Indexes of the rows that a claim's `Task:` line names: the row's bold
    title stands in the line, whatever the line puts around it and however
    it quotes it (`Task: AGENTS.md row — 'with' statements are a parse
    error (ECMA-262 …)` names the row **`with` statements are a parse
    error.**). A title of fewer than 16 letters names nothing: it would be
    found in lines that only happen to use its words.

    With `heading` (a function that gives the heading of a row's file:
    `heading_of`), a row is named by its file as well: the line has the
    file's path, or the file's heading. The heading of a task's file is the
    title its row had when the text was moved there, and a row's title is
    rewritten by every pull request that does a piece of it. On 4 December
    2026 #738's line began "The vendored reftest pairs are triaged by hand",
    which is the heading of `docs/tasks/714-...md`; the row was called
    "Reftest pairs from web-platform-tests are graded by pixel agreement
    since Phase 714" by then, so the line named no row, and the question
    `merge N` asks of a pull request that names one was not asked."""
    span = table_span(lines)
    if span is None:
        return set()
    said = [plain(task) for task in tasks if task]
    held = set()
    for i in range(*span):
        title = title_of(lines[i])
        if title is not None and len(plain(title)) >= 16 and any(plain(title) in line for line in said):
            held.add(i)
            continue
        path = task_file(lines[i]) if heading is not None else None
        if path is None:
            continue
        of_file = plain(heading(lines[i]) or "")
        if any(path in task for task in tasks if task) or (len(of_file) >= 16 and any(of_file in line for line in said)):
            held.add(i)
    return held


def text_of(row: str) -> str:
    """The text of a row's file, when the row has one and the file is here."""
    path = task_file(row)
    if path is None or not (ROOT / path).is_file():
        return ""
    return (ROOT / path).read_text(encoding="utf-8")


def heading_of(row: str) -> str:
    """The heading of a row's file, its first line without the `# `; nothing
    when the row has no file, or the file is not here."""
    first = text_of(row).split("\n", 1)[0]
    return first[2:].strip() if first.startswith("# ") else ""


def rows_like(tasks: list[str], lines: list[str]) -> set[int]:
    """Indexes of the rows a `Task:` line is most probably about when it
    names none: for each line, the three rows that share the most of its
    telling words with it, those of them that share two at least. A telling
    word has five letters or more and stands in fewer than one row in five.
    (`Task:
    Finish label activation by forwarding a click on a <label> to its
    associated control` is about the row **A click on a `<label>` activates
    its labeled control.**) A wrong guess costs an empty row that is put in
    at the next watch and not at this one; a row not guessed costs its pull
    request a conflict."""
    span = table_span(lines)
    if span is None:
        return set()

    def words(text: str) -> set[str]:
        return set(re.findall(r"[a-z0-9][a-z0-9-]{4,}", plain(text)))

    rows = {i: words(lines[i] + " " + text_of(lines[i])) for i in range(*span) if not is_empty_row(lines[i])}
    seen: dict[str, int] = {}
    for mine in rows.values():
        for word in mine:
            seen[word] = seen.get(word, 0) + 1
    common = {word for word, count in seen.items() if count * 5 > max(len(rows), 5)}
    held = set()
    for task in tasks:
        telling = words(task) - common
        scored = sorted(((len(telling & mine), -i) for i, mine in rows.items()), reverse=True)
        held |= {-i for shared, i in scored[:3] if shared >= 2}
    return held


def _git(*args: str) -> str:
    done = subprocess.run(["git", *args], cwd=ROOT, capture_output=True, text=True)
    if done.returncode != 0:
        sys.exit(f"git {' '.join(args)} failed: {done.stderr.strip()[:200]}")
    return done.stdout


def fetch_head(number: int, ref: str, fetch=None, wait=time.sleep, tries: int = 5, pause: float = 3.0) -> int:
    """The head of pull request #N, fetched to `ref`: how many times it was
    asked for. It is asked again, a few seconds later, when GitHub says it has
    no such ref, and only that.

    A pull request is in the list of the open ones a few seconds before its
    `refs/pull/N/head` can be fetched. On 4 December 2026 at 03:06:59 #742
    was seconds old when the landing session's `watch.sh full 735` came to
    this step: "couldn't find remote ref refs/pull/742/head", the step
    stopped, and `full` with it, with the lot built and nothing pushed. The
    same command half a minute later went through. A lot that is not built
    while the next command of the line goes on is what `taken` had to be
    made safe against on 25 November.

    Any other failure stops at once, as before, and so does this one when
    the ref has not come after `tries` times: what an open pull request
    holds is not guessed."""
    def real(n: int, to: str) -> tuple[int, str]:
        done = subprocess.run(["git", "fetch", "-q", "origin", f"+refs/pull/{n}/head:{to}"],
                              cwd=ROOT, capture_output=True, text=True)
        return done.returncode, done.stderr.strip()

    fetch = fetch or real
    for asked in range(1, tries + 1):
        code, said = fetch(number, ref)
        if code == 0:
            return asked
        if "couldn't find remote ref" not in said or asked == tries:
            sys.exit(f"git fetch -q origin +refs/pull/{number}/head:{ref} failed"
                     f"{f' {asked} times' if asked > 1 else ''}: {said[:200]}")
        wait(pause)
    return tries


def lines_changed(old: list[str], diff: str) -> set[str]:
    """The lines of `old` that a `git diff --unified=0` from it changed or
    removed, and the one above and the one below each such place (for a pure
    insertion: the line it follows and the line it precedes)."""
    wanted: set[str] = set()
    for line in diff.splitlines():
        hunk = _HUNK.match(line)
        if not hunk:
            continue
        start = int(hunk.group(1))
        count = 1 if hunk.group(2) is None else int(hunk.group(2))
        low, high = (start - 1, start + count) if count else (start, start + 1)
        for number in range(low, high + 1):
            if 1 <= number <= len(old):
                wanted.add(old[number - 1])
    return wanted


def lines_added(diff: str) -> set[str]:
    """The lines a `git diff` put in."""
    return {line[1:] for line in diff.splitlines() if line.startswith("+") and not line.startswith("+++")}


def left_at(ref: str) -> str:
    """The commit at which `ref` left this branch.

    For a pull request this branch has merged as it is (a member of the lot)
    HEAD has every commit of `ref`, so `git merge-base HEAD ref` is `ref`
    itself, and asked from there `ref` changed nothing. The question is then
    asked of the branch as it was before that merge."""
    head = _git("rev-parse", ref).strip()
    base = _git("merge-base", "HEAD", ref).strip()
    if base != head:
        return base
    for line in _git("rev-list", "--first-parent", "--merges", "--parents", "-n", "400", "HEAD").splitlines():
        commit, first, *others = line.split()
        if head in others:
            return _git("merge-base", first, ref).strip()
    return base


def rows_a_ref_holds(ref: str, lines: list[str]) -> set[int]:
    """Indexes, in `lines`, of the rows that `ref` changed since it left this
    branch, of the rows it put something beside, and of the rows it put in.

    The last are in `lines` only when this branch has merged `ref`: a member
    of the lot. Until 3 December 2026 a member held nothing but the rows its
    `Task:` line names, because its changes were asked for from its own head
    (`left_at`). That evening #675 had added its row as the last line of the
    file, with no line end; `--write` gave the line its end; #675 landed as it
    was, and GitHub would not merge the watch's own pull request: from `main`
    as it was before the lot, `main` had the row without a line end and that
    branch had it with one."""
    base = left_at(ref)
    old = _git("show", f"{base}:{DOCUMENT}").split("\n")
    diff = _git("diff", "--unified=0", base, ref, "--", DOCUMENT)
    wanted = lines_changed(old, diff) | lines_added(diff)
    # A row whose text is in a file is held by the pull request that changes
    # the file: it is at work on that task, and strikes the row when it is done.
    files = set(_git("diff", "--name-only", base, ref, "--", TASKS).split())
    return {i for i, line in enumerate(lines)
            if line.startswith("|") and not is_empty_row(line) and (line in wanted or task_file(line) in files)}


def last_line_is_held(lines: list[str], held: set[int]) -> bool:
    """Whether the last line of the file is a row that a pull request holds."""
    return bool(lines) and lines[-1] != "" and (len(lines) - 1) in held


def open_pull_requests() -> list[dict]:
    done = subprocess.run(
        ["gh", "pr", "list", "--state", "open", "--limit", "100", "--json", "number,title,body"],
        cwd=ROOT, capture_output=True, text=True)
    if done.returncode != 0:
        sys.exit(f"gh pr list failed: {done.stderr.strip()[:200]}")
    return [pr for pr in json.loads(done.stdout)
            if not re.match(r"^(BOARD|WATCH):", pr["title"])]


def report(lines: list[str]) -> str | None:
    """One line for check_docs.py, or None when there is nothing to say."""
    span = table_span(lines)
    if span is None:
        return None
    first, end = span
    if not any(is_empty_row(line) for line in lines[first:end]):
        return None  # a tree from before the empty rows: nothing to hold it to
    rows = sum(1 for line in lines[first:end] if not is_empty_row(line))
    cut = breaks(lines)
    if cut:
        return (f"  note  {DOCUMENT}: a blank line at line {cut[0] + 1} cuts the table \"Open tasks\" in two: "
                f"the rows under it are not rows of the table any more. Take the blank line out "
                f"(tools/ci/check_rows.py --write does)")
    bad = touching(lines)
    if not bad:
        return f"  ok    {DOCUMENT}: an empty row stands between the {rows} rows of \"Open tasks\""
    names = "; ".join(f"line {i + 1} ({(title_of(lines[i]) or lines[i][2:40])[:40]})" for i in bad[:3])
    return (f"  note  {DOCUMENT}: {len(bad)} of the {rows} rows of \"Open tasks\" have a row directly under "
            f"them: {names}. Nothing for you to do but this: put `{EMPTY_ROW}` above a row you add. "
            f"The others are beside rows that open pull requests hold, and the landing session puts "
            f"them in at the end of a watch; one put in by hand conflicts with those pull requests")


def self_test() -> int:
    head = ["# x", "", HEADING, "", "Words.", "", "| Task | Files | Described in | Note |",
            "| :--- | :--- | :--- | :--- |"]
    a, b, c = "| **A long first task.** x | f | d | n |", "| ~~**The second task of three**~~ | f | d | n |", "| **c** | f | d | n |"
    table = head + [a, b, c]
    done = head + [a, EMPTY_ROW, b, EMPTY_ROW, c]
    d2 = "| ~~**Another that is finished**~~ **Done in Phase 9** | f | d | n |"
    old = ["one", "two", "three", "four", "five"]
    long_cell = "**A long first task.** It did this. **Still open:** the `x | y` rest."
    long_row = f"| {long_cell} | `src/a.cpp` |  | a note |"
    c_row = "| **The third of the tasks** words | f | d | n |"
    filed = head + ["| **Reftest pairs are graded by pixel agreement since Phase 714** ([task](docs/tasks/714-the-vendored-pairs.md)) | | | |"]
    checks: list[tuple[str, object, object]] = [
        ("an empty row is pipes and spaces", is_empty_row("| | | | |"), True),
        ("and may be written tight", is_empty_row("||||"), True),
        ("a row with a word in it is not empty", is_empty_row("| | x | | |"), False),
        ("the delimiter row is not an empty row", is_empty_row("| :--- | :--- |"), False),
        ("the table is found under its heading", table_span(table), (8, 11)),
        ("no heading, no table", table_span(["| a |", "| :--- |", "| b |"]), None),
        ("a heading without a table has none", table_span(["## Open tasks", "", "## Next", "| a |", "| :--- |"]), None),
        ("two of three rows have a row under them", touching(table), [8, 9]),
        ("none when an empty row stands between", touching(done), []),
        ("the last row wants nothing under it", touching(head + [a, EMPTY_ROW, b]), []),
        ("writing puts one between each two", separated(table), (done, 2, 0)),
        ("writing twice changes nothing", separated(done), (done, 0, 0)),
        ("a held row keeps both its sides", separated(table, {9}), (table, 0, 2)),
        ("holding the first row leaves one place", separated(table, {8}), (head + [a, b, EMPTY_ROW, c], 1, 1)),
        ("lines after the table are not rows", touching(table + ["", "| x | y |", "| z | w |"]), [8, 9]),
        ("a tree without empty rows gets no report", report(table), None),
        ("a table in order is reported as ok", (report(done) or "").startswith("  ok "), True),
        ("a row that touches is a note", (report(head + [a, EMPTY_ROW, b, c]) or "").startswith("  note "), True),
        ("a row's title is its bold beginning", title_of(a), "A long first task."),
        ("struck or not", title_of(b), "The second task of three"),
        ("a Task line names its row", rows_named(["**A long first task.** In words"], table), {8}),
        ("however it quotes it", rows_named(["AGENTS.md row — 'the SECOND task of three' (ECMA-262)"], table), {9}),
        ("a line that names no row holds none", rows_named(["Implement PBKDF2 in SubtleCrypto"], table), set()),
        ("a short title names nothing", rows_named(["c", "**c**"], table), set()),
        ("a line that has the heading of a row's file names no row, as before (#738)",
         rows_named(["The vendored pairs are triaged by hand: the piece this takes"], filed), set()),
        ("...and names it when the files are asked",
         rows_named(["The vendored pairs are triaged by hand: the piece this takes"], filed, lambda row: "The vendored pairs are triaged by hand"), {8}),
        ("...and so does a line that has the file's path",
         rows_named(["section 3 of docs/tasks/714-the-vendored-pairs.md, the first two"], filed, lambda row: ""), {8}),
        ("...a row with no file is named by its title alone, and a short heading names nothing",
         [rows_named(["The heading of some file, long enough"], table, lambda row: "The heading of some file, long enough"),
          rows_named(["graded: by hand"], filed, lambda row: "by hand")], [set(), set()]),
        ("a line that names no row is about the one it shares words with",
         rows_like(["Finish the longest first tasks: words about nothing"], head + ["| **A long first task.** words, nothing, longest, tasks | f | d | n |", EMPTY_ROW, b]), {8}),
        ("one shared word is too few", rows_like(["Finish the longest ones"], head + ["| **A long first task.** words, nothing, longest, tasks | f | d | n |", EMPTY_ROW, b]), set()),
        ("and about none when it shares too few", rows_like(["Implement PBKDF2 in SubtleCrypto"], table), set()),
        ("the Task line is read from a claim", _TASK.findall("Task: **A long first task.** In words\nFiles: x"), ["**A long first task.** In words"]),
        ("words only", plain("**`with`** 'statements'  are a ~~parse~~ error."), "with statements are a parse error"),
        ("a blank line with a row under it cuts the table", breaks(table + ["", c, a]), [11]),
        ("two of them are two", breaks(table + ["", c, "", a]), [11, 13]),
        ("a blank line with another table under it does not", breaks(table + ["", "| x | y |", "| :--- | :--- |", "| z | w |"]), []),
        ("two blank lines with a row under them cut it too, and both are found", breaks(table + ["", "", c, a]), [11, 12]),
        ("blank lines in two places are all found", breaks(table + ["", c, "", "", "", a]), [11, 13, 14, 15]),
        ("blank lines at the end of the table, with text under them, are not a cut", breaks(table + ["", "", "Text."]), []),
        ("two blank lines with another table under them are not a cut",
         breaks(table + ["", "", "| x | y |", "| :--- | :--- |", "| z | w |"]), []),
        ("nor one with words under it", breaks(table + ["", "Words."]), []),
        ("mending takes it out", mended(table + ["", c, a]), (table + [c, a], 1)),
        ("a cut table is a note", "cuts the table" in (report(done + ["", a]) or ""), True),
        ("a changed line holds itself and its neighbours", lines_changed(old, "@@ -3 +3 @@\n-three\n+3"), {"two", "three", "four"}),
        ("an insertion holds the lines it stands between", lines_changed(old, "@@ -2,0 +3 @@\n+new"), {"two", "three"}),
        ("a removal of two holds four", lines_changed(old, "@@ -2,2 +1,0 @@\n-two\n-three"), {"one", "two", "three", "four"}),
        ("the lines a diff put in are held where the branch has them (#675's row, 3 December)",
         lines_added("--- a/AGENTS.md\n+++ b/AGENTS.md\n@@ -2,0 +3,2 @@\n+| | | | |\n+| **new** | f | d | n |\n-| gone |"),
         {"| | | | |", "| **new** | f | d | n |"}),
        ("a file whose last line is a row that is held is not given its line end", last_line_is_held(table, {10}), True),
        ("one whose last row is nobody's is given it", last_line_is_held(table, {9}), False),
        ("a file that ends with a newline has no such line", last_line_is_held(table + [""], {10}), False),
        ("a row whose title is struck through is finished", [is_done_row(row) for row in (a, b, c, EMPTY_ROW)], [False, True, False, False]),
        ("a finished row goes, and the empty row under it with it", retired(done), (head + [a, EMPTY_ROW, c], [b], 0)),
        ("...the one above it when it was the last row", retired(head + [a, EMPTY_ROW, b]), (head + [a], [b], 0)),
        ("...the one under it when it was the first", retired(head + [b, EMPTY_ROW, c]), (head + [c], [b], 0)),
        ("two finished rows one under the other leave one empty row between their neighbours",
         retired(head + [a, EMPTY_ROW, b, EMPTY_ROW, d2, EMPTY_ROW, c]), (head + [a, EMPTY_ROW, c], [b, d2], 0)),
        ("...and none when they were the last two", retired(head + [a, EMPTY_ROW, b, EMPTY_ROW, d2]), (head + [a], [b, d2], 0)),
        ("a finished row that touched the row under it takes no empty row with it",
         retired(head + [a, EMPTY_ROW, b, c]), (head + [a, EMPTY_ROW, c], [b], 0)),
        ("it stays while a pull request holds it, the row above it or the row under it",
         [retired(done, {held})[1:] for held in (8, 10, 12)], [([], 1), ([], 1), ([], 1)]),
        ("...and goes when what is held is further off",
         retired(head + [a, EMPTY_ROW, c, EMPTY_ROW, b, EMPTY_ROW, c], {8})[1:], ([b], 0)),
        ("a table with no finished row is left as it is", retired(head + [a, EMPTY_ROW, c]), (head + [a, EMPTY_ROW, c], [], 0)),
        ("the rows are put at the end of the file of finished rows, which is begun when it is not there",
         archived("", [b]), (ARCHIVE_HEAD + b + "\n", 1)),
        ("...and a row that stands there already is not put there twice",
         archived(ARCHIVE_HEAD + b + "\n", [b, d2]), (ARCHIVE_HEAD + b + "\n" + d2 + "\n", 1)),
        ("a row's cells are read with a bar in a code span, or after a backslash, as text",
         cells_of("| **A** `x | y` and \\| | `f` | | n |"), ["**A** `x | y` and \\|", "`f`", "", "n"]),
        ("a cell is cut into paragraphs where a sentence ends and the next begins in bold",
         paragraphs("**A task.** It did this. **Phase 7** did that (`a. **b**` is code). **Still open:** the rest."),
         ["**A task.** It did this.", "**Phase 7** did that (`a. **b**` is code).", "**Still open:** the rest."]),
        ("...and nowhere else: not after a colon, not before words that are not bold",
         paragraphs("**A task**: two things: **one** and two. Then three."), ["**A task**: two things: **one** and two. Then three."]),
        ("the paragraphs joined by a space are the cell", " ".join(paragraphs(long_cell)), long_cell),
        ("a row becomes a file: the title, the paragraphs, the other cells under their names", as_file(long_row),
         "# A long first task.\n\n**A long first task.** It did this.\n\n**Still open:** the `x | y` rest.\n\n"
         "## Files\n\n`src/a.cpp`\n\n## Note\n\na note\n"),
        ("...and the file read back is the row, to the letter", as_row(as_file(long_row) or ""), long_row),
        ("a row written tight is read back with a space on each side of its bars",
         as_row(as_file("| **A long first task.** x.|f| | n |") or ""), "| **A long first task.** x. | f |  | n |"),
        ("a row without a title in bold is not made a file, nor one of three cells",
         [as_file("| A long first task | f | d | n |"), as_file("| **A long first task.** | f | d |")], [None, None]),
        ("a file that is not such a file is no row", as_row("Words.\n"), None),
        ("a name is the title's words, small, with dashes", name_for("**`with`** statements are a parse error.", set()),
         "with-statements-are-a-parse-error.md"),
        ("...cut at a word when it is long", name_for("a " + "word " * 30, set()), "a-" + "-".join(["word"] * 11) + ".md"),
        ("...and numbered when it is taken", name_for("A task", {"a-task.md", "a-task-2.md"}), "a-task-3.md"),
        ("the row that stays is its title and the link", short_row(long_row, "docs/tasks/a-long-first-task.md"),
         "| **A long first task.** ([task](docs/tasks/a-long-first-task.md)) | | | |"),
        ("...struck through when the row is",
         short_row("| ~~**A long first task.**~~ **Done in Phase 9**: all of it. | f | d | n |", "docs/tasks/a-long-first-task.md"),
         "| ~~**A long first task.**~~ ([task](docs/tasks/a-long-first-task.md)) | | | |"),
        ("a file with no table has nothing to move", split(["# Rules", "", "words"]), (["# Rules", "", "words"], {}, 0, [])),
        ("...which is where its file is read from", task_file(short_row(long_row, "docs/tasks/a-long-first-task.md")),
         "docs/tasks/a-long-first-task.md"),
        ("a row with no such link has no file", task_file(long_row), None),
        ("splitting moves each row's text out and leaves the finished and the empty rows",
         split(head + [long_row, EMPTY_ROW, b, EMPTY_ROW, c_row])[:1] + tuple(split(head + [long_row, EMPTY_ROW, b, EMPTY_ROW, c_row])[2:]),
         (head + ["| **A long first task.** ([task](docs/tasks/a-long-first-task.md)) | | | |", EMPTY_ROW, b, EMPTY_ROW,
                  "| **The third of the tasks** ([task](docs/tasks/the-third-of-the-tasks.md)) | | | |"], 0, [])),
        ("...into files named by the titles", sorted(split(head + [long_row, EMPTY_ROW, c_row])[1]),
         ["docs/tasks/a-long-first-task.md", "docs/tasks/the-third-of-the-tasks.md"]),
        ("a row that a pull request holds stays as it is", split(head + [long_row, EMPTY_ROW, c_row], {8})[0::2],
         (head + [long_row, EMPTY_ROW, "| **The third of the tasks** ([task](docs/tasks/the-third-of-the-tasks.md)) | | | |"], 1)),
        ("...and so does a row that touches a held one", split(head + [long_row, c_row], {8})[0::2], (head + [long_row, c_row], 2)),
        ("a row that has its file is not split again",
         split(split(head + [long_row, EMPTY_ROW, c_row])[0]), (split(head + [long_row, EMPTY_ROW, c_row])[0], {}, 0, [])),
        ("a name that a file has already is not given twice",
         sorted(split(head + [long_row], taken={"a-long-first-task.md"})[1]), ["docs/tasks/a-long-first-task-2.md"]),
        ("a row that cannot be read as four cells is named and left", split(head + ["| **A long first task.** | f | d |"])[2:], (0, [8])),
    ]

    def fetched(answers: list[tuple[int, str]]) -> tuple[object, int, int]:
        """What `fetch_head` does when GitHub answers these, one after another:
        what it returned (or the word it stopped with), how often it asked, how often it waited."""
        asked, waited = [], []

        def fetch(n: int, ref: str) -> tuple[int, str]:
            asked.append(n)
            return answers[min(len(asked), len(answers)) - 1]
        try:
            got: object = fetch_head(742, "refs/remotes/origin/pr742", fetch, waited.append)
        except SystemExit as stop:
            got = str(stop).split(" failed", 1)[-1]
        return got, len(asked), len(waited)

    no_ref = (128, "fatal: couldn't find remote ref refs/pull/742/head")
    checks += [
        ("a pull request whose head GitHub has is fetched once", fetched([(0, "")]), (1, 1, 0)),
        ("one that is seconds old is asked for again until its ref is there (#742)", fetched([no_ref, no_ref, (0, "")]), (3, 3, 2)),
        ("...and after five times that is a failure",
         fetched([no_ref]), (" 5 times: fatal: couldn't find remote ref refs/pull/742/head", 5, 4)),
        ("any other failure stops at once",
         fetched([(128, "fatal: unable to access 'https://github.com/': Could not resolve host"), (0, "")]),
         (": fatal: unable to access 'https://github.com/': Could not resolve host", 1, 0)),
    ]
    failed = 0
    for what, got, want in checks:
        if got != want:
            failed += 1
            print(f"  FAIL  {what}: got {got!r}, expected {want!r}")
    print(f"check_rows --self-test: {len(checks) - failed} of {len(checks)} passed")
    return 1 if failed else 0


def main(arguments: list[str]) -> int:
    if arguments == ["--self-test"]:
        return self_test()
    path = ROOT / DOCUMENT
    lines = path.read_text(encoding="utf-8").split("\n")
    if table_span(lines) is None:
        sys.exit(f"{DOCUMENT} has no table under \"{HEADING}\"")
    if not arguments:
        print(report(lines) or f"  note  {DOCUMENT}: no empty row stands between the rows of \"Open tasks\": "
                               f"a tree from before 24 November 2026 (tools/ci/check_rows.py --write)")
        return 0
    if arguments[0] == "--unsplit" and len(arguments) == 2:
        name = arguments[1] if arguments[1].endswith(".md") else arguments[1] + ".md"
        target = ROOT / (name if "/" in name else f"{TASKS}/{name}")
        row = as_row(target.read_text(encoding="utf-8")) if target.is_file() else None
        if row is None:
            sys.exit(f"{arguments[1]} is not a file that --split made")
        print(row)
        return 0
    if arguments[0] not in ("--write", "--move-done", "--split"):
        sys.exit(__doc__)
    rest = arguments[1:]
    lines, joined = mended(lines)
    if joined:
        print(f"check_rows: {joined} blank line(s) that cut the table in two taken out")
    held: set[int] = set()
    if rest in ([], ["--open"]) or (len(rest) == 2 and rest[0] == "--except"):
        merged = {int(n) for n in rest[1].split(",")} if rest[:1] == ["--except"] else set()
        for pr in open_pull_requests():
            if pr["number"] in merged:
                continue
            ref = f"refs/remotes/origin/pr{pr['number']}"
            fetch_head(pr["number"], ref)
            tasks = _TASK.findall(pr["body"] or "")
            mine = rows_a_ref_holds(ref, lines) | rows_named(tasks, lines)
            mine = mine or rows_like(tasks, lines)
            if mine:
                print(f"  #{pr['number']} holds: " + "; ".join((title_of(lines[i]) or lines[i][2:40])[:44] for i in sorted(mine)))
            held |= mine
    elif rest[:1] == ["--keep-clear-of"] and len(rest) > 1:
        for ref in rest[1:]:
            held |= rows_a_ref_holds(ref, lines)
    else:
        sys.exit(__doc__)
    if arguments[0] == "--move-done":
        out, rows, left = retired(lines, held)
        store = ROOT / ARCHIVE
        text, put = archived(store.read_text(encoding="utf-8") if store.exists() else "", rows)
        if put:
            store.write_text(text, encoding="utf-8")
        if rows or joined:
            path.write_text("\n".join(out), encoding="utf-8")
        print(f"check_rows: {len(rows)} finished row(s) moved out of the table, {put} of them put into {ARCHIVE}; "
              f"{left} left where they are, in or beside a row that an open pull request holds")
        return 0
    if arguments[0] == "--split":
        folder = ROOT / TASKS
        taken = {entry.name for entry in folder.iterdir()} if folder.is_dir() else set()
        out, files, left, odd = split(lines, held, taken)
        for name, text in files.items():
            (ROOT / name).parent.mkdir(parents=True, exist_ok=True)
            (ROOT / name).write_text(text, encoding="utf-8")
        if files or joined:
            path.write_text("\n".join(out), encoding="utf-8")
        for i in odd:
            print(f"  not four cells: line {i + 1}, {len(cells_of(lines[i]))} cells: {(title_of(lines[i]) or lines[i][2:40])[:60]}")
        print(f"check_rows: the text of {len(files)} row(s) moved to files of {TASKS}/; {left} left as they are, "
              f"in or beside a row that an open pull request holds" + (f"; {len(odd)} that could not be read as a row "
                                                                         f"of four cells left as they are" if odd else ""))
        return 0
    out, added, left = separated(lines, held)
    # The file ends with a newline. On 30 November 2026 #638 put a new task's
    # row at the very end of the table with a tool that wrote no newline
    # after it; every check passed, and the next pull request to add a row
    # there would have changed that last line too, and met every other one
    # that did.
    # Not while an open pull request holds that last line: one that this
    # branch has merged as it is brings the line to `main` without its end,
    # and the two then differ in a line both put in (`rows_a_ref_holds`).
    # The end is written by the first watch after it has landed.
    unended = bool(out) and out[-1] != ""
    waits = unended and last_line_is_held(lines, held)
    if unended and not waits:
        out = out + [""]
    if added or joined or (unended and not waits):
        path.write_text("\n".join(out), encoding="utf-8")
    print(f"check_rows: {added} empty row(s) put in; {left} place(s) left alone beside a row that an open pull request holds"
          + ("; the file does not end with a newline, and is left so while an open pull request holds its last line" if waits
             else "; the file did not end with a newline, and does now" if unended else ""))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
