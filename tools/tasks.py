#!/usr/bin/env python3
"""The table "Open tasks" of AGENTS.md, and the files its tasks are written in.

    python3 tools/tasks.py             the open tasks: one line each, and what the task says is still open
    python3 tools/tasks.py N           task N whole: its file (docs/tasks/NAME.md), or its row
    python3 tools/tasks.py WORD ...    the tasks that have every WORD (one task: printed whole)
    python3 tools/tasks.py --all       the list with the rows that are done as well
    python3 tools/tasks.py --done      the tasks that are done: the rows moved to docs/tasks-done.md
    python3 tools/tasks.py --sizes     what each section of AGENTS.md weighs
    python3 tools/tasks.py --self-test

Since 30 November 2026 a row of the table is the task's title and a link,
`([task](docs/tasks/NAME.md))`, and what the row used to say is that file:
the task in paragraphs, then its files, where it is described, and a note.
AGENTS.md was 389 KB that day and 270 of them were the rows; a reader of
files gives back 256 KB of a file and leaves the middle out. The landing
session moved the rows (tools/ci/check_rows.py --split), each when no open
pull request held it, so for a time some rows are still whole lines of the
table: this prints either kind the same way.

Why. An agent begins by reading AGENTS.md, and on 28 November 2026 that
file was 383 KB, some 97,000 tokens. 105 KB of it were the rules. The other
277 KB were this table: 97 rows, 29 of them done and struck through, 3 KB
each on average and the longest 14 KB, every one a paragraph that tells
what the phases behind it did and ends with what is still open. In the 47
open rows that name what is still open, those words were 26 KB of 183. An
agent needs the rules, a list to choose from, and one row. Read whole, the
table took more room in its context than everything else it would read
that day, and the person had just said that one agent's long chat had
begun to tell on its work.

It is the story of ARCHITECTURE.md and AUDIT.md over again ("Notice", at
the top of AGENTS.md: 731 KB read to find two integers). Those were moved
into files. This table is still one, because every pull request rewrites
its row and the tools that keep two of them from colliding read rows
(check_rows.py, check_docs.py, tools/watch/carry_rows.py): this reads it
for the agent instead, and changes nothing.

N is the row's place in the table as it is now, counted without the empty
rows. It is good for the list just printed, not for tomorrow: a new row
goes under the row it came from. A pull request names its task by the
row's first words, as before.

The rows whose task is done leave the table at the end of a watch, since
29 November 2026 (tools/ci/check_rows.py --move-done), for
docs/tasks-done.md: 29 of the 101 rows that day, 54 KB. `--done` lists
them, `--all` lists them under the table's rows, and WORD ... finds a row
there as it does in the table; such a row has no N.

The table is the checkout's, and a checkout is as old as its last merge of
`main`. Since 1 December 2026 this tool asks git how far the checkout is
behind `main` as GitHub has it, says so above the list and under it, and
marks DONE ON MAIN every row that is open here and finished there
(`against_main`, below, has what happened). It still prints the
checkout's table: your own row, changed here, is read here.
"""

from __future__ import annotations

import os
import re
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SECTION = "## Open tasks"
DONE = "docs/tasks-done.md"
FILE = re.compile(r"\(\[task\]\((docs/tasks/[A-Za-z0-9._-]+\.md)\)\)")


def read_file(path: str) -> str | None:
    """The text of a task's file, or None when it is not here."""
    target = ROOT / path
    return target.read_text(encoding="utf-8") if target.is_file() else None


def cells(line: str) -> list[str]:
    """The cells of one row. A `|` inside a code span, or after a backslash, is text."""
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


def rows(text: str, read=read_file) -> list[dict]:
    """The rows of the table, in order, without the header and the empty rows.
    A row whose text is in a file has it under "file" (the path) and "body"
    (the file's text; None when the file is not there), and weighs both."""
    start = text.find(f"\n{SECTION}\n")
    if start < 0:
        return []
    found = []
    for number, line in enumerate(text[:start].count("\n") * [""] + text[start:].split("\n")):
        if not line.startswith("|"):
            continue
        parts = cells(line)
        if not any(parts) or parts[0] == "Task" or set("".join(parts)) <= set(":- "):
            continue
        first = parts[0]
        done = first.startswith("~~")
        bold = re.search(r"\*\*(.+?)\*\*", first)
        title = (bold.group(1) if bold else first[:120]).strip()
        row = {"line": number, "title": title, "done": done, "size": len(line.encode()),
               "cells": parts, "text": line, "file": None, "body": None}
        link = FILE.search(line)
        if link:
            row["file"] = link.group(1)
            row["body"] = read(link.group(1))
            if row["body"] is not None:
                row["size"] += len(row["body"].encode())
                row["text"] = line + "\n" + row["body"]
        found.append(row)
    return found


def done_rows(text: str, read=read_file) -> list[dict]:
    """The rows of the file the finished rows are moved to: every line of it that is a row."""
    return rows(f"\n{SECTION}\n" + text, read)


def still_open(row: dict, width: int = 230) -> str:
    """What the row says is still open: from its last "still open" on, cut to `width`."""
    text = row["cells"][0] if row["cells"] else row["text"]
    if row.get("body"):
        # The file: the task's paragraphs, up to the first of its other parts.
        text = re.split(r"(?m)^## ", row["body"].split("\n", 1)[-1])[0]
    at = [m.start() for m in re.finditer(r"(?i)\bstill open\b|\bremain(?:s|ing)? open\b|\bstays open\b", text)]
    if not at:
        return ""
    piece = re.sub(r"\s+", " ", text[at[-1]:]).strip(" *:.")
    return piece if len(piece) <= width else piece[:width].rsplit(" ", 1)[0] + " ..."


def listing(found: list[dict], everything: bool, gone: dict[int, str] | None = None) -> list[str]:
    """The open rows, each with its place. `gone` is the places of the rows
    that are open here and done on `main` (`done_since`), with their phase."""
    out = []
    for place, row in enumerate(found, 1):
        if row["done"] and not everything:
            continue
        mark = "done " if row["done"] else ""
        if gone and place in gone:
            out.append(f"{place:>3}  {row['size'] / 1024:4.1f} KB  {done_on_main_mark(gone[place])}: {row['title'][:90]}")
            continue
        out.append(f"{place:>3}  {row['size'] / 1024:4.1f} KB  {mark}{row['title'][:110]}")
        rest = still_open(row)
        if rest and not row["done"]:
            out.append(f"       {rest}")
    return out


def plain(title: str) -> str:
    """A title's words: no backticks, quotes, asterisks or tildes, small letters."""
    return " ".join(re.sub(r"[`'\"‘’“”*~]", "", title).lower().split()).rstrip(".")


def done_on_main_mark(phase: str) -> str:
    return "DONE ON MAIN" + (f" in Phase {phase}" if phase else "")


def done_since(found: list[dict], on_main: list[dict]) -> dict[int, str]:
    """The rows that are open here and done on `main`: place here -> the
    phase that did it ("" when its row does not say). `on_main` is the rows
    of `main`'s table and of its docs/tasks-done.md. A row is known by its
    title, as a pull request's `Task:` line knows it; a title that `main`
    has on an open row as well (a task opened again) is not done."""
    finished = {}
    for row in on_main:
        if row["done"]:
            phase = re.search(r"Done in Phase (\d+)", row["text"])
            finished.setdefault(plain(row["title"]), phase.group(1) if phase else "")
    for row in on_main:
        if not row["done"]:
            finished.pop(plain(row["title"]), None)
    return {place: finished[plain(row["title"])] for place, row in enumerate(found, 1)
            if not row["done"] and plain(row["title"]) in finished}


def behind_words(behind: int, since: str, gone: dict[int, str]) -> list[str]:
    """What to say above a table that is older than `main`'s."""
    if not behind:
        return []
    out = [f"!! This checkout is {behind} commit(s) behind `main`" + (f": it has `main` as it was on {since} UTC" if since else "")
           + ", and the table of this checkout is that old."]
    if gone:
        out.append(f"!! {len(gone)} task(s) that are open here are DONE ON MAIN: row(s) {', '.join(str(place) for place in sorted(gone))}. "
                   "A task that is done is not done again.")
    out.append("!! Before you pick a task: `git fetch origin && git merge origin/main`, and ask again. (A branch with no work on it "
               "loses nothing by that. A pull request that is finished and waits for a watch is left as it is: AGENTS.md, "
               "\"Working together\".)")
    return out


def git(*arguments: str, seconds: int = 20) -> str | None:
    """What a git command prints in this checkout, or None when it fails or
    takes too long: this tool lists the table with or without git."""
    try:
        done = subprocess.run(["git", "-C", str(ROOT), *arguments], capture_output=True, text=True, timeout=seconds,
                              env=dict(os.environ, TZ="UTC", LC_ALL="C"))
    except (OSError, subprocess.TimeoutExpired):
        return None
    return done.stdout if done.returncode == 0 else None


def against_main(found: list[dict]) -> tuple[int, str, dict[int, str]]:
    """How far this checkout is behind `main` as GitHub has it: the commits
    of `main` that are not here, the time of the newest that is, and the
    rows that are open here and done there. (0, "", {}) when it has all of
    `main`, or when git cannot say.

    On 1 December 2026 an agent whose sandbox had been made the day before
    listed the open tasks, took row 28, and claimed it (#655). `main` had
    moved 47 commits since the sandbox was made, and #642 had done that task
    24 hours before. This tool read the table of the checkout and said
    nothing of its age; `check_pr.py claim 655` compared the claim with the
    open pull requests, and #642 was open no more. A sandbox keeps the
    `main` of the minute it was made, however long the chat rests after."""
    git("fetch", "-q", "origin", "+refs/heads/main:refs/remotes/origin/main")
    count = (git("rev-list", "--count", "HEAD..origin/main") or "").strip()
    if not count.isdigit() or int(count) == 0:
        return 0, "", {}
    base = (git("merge-base", "HEAD", "origin/main") or "").strip()
    since = (git("log", "-1", "--format=%cd", "--date=format-local:%d %B at %H:%M", base) or "").strip().lstrip("0") if base else ""
    on_main = rows(git("show", "origin/main:AGENTS.md") or "", lambda path: None)
    on_main += done_rows(git("show", f"origin/main:{DONE}") or "", lambda path: None)
    return int(count), since, done_since(found, on_main)


def whole(place: int, row: dict, around: tuple[str, str] = ("", "")) -> list[str]:
    """A task, whole. `around` is the titles of the rows above and under it
    in the table: a task's text says "the row above" and "the next row", and
    in a file of its own it stands beside nothing."""
    names = ("Task", "Files", "Described in", "Note")
    if place:
        out = [f"row {place} of the table, line {row['line'] + 1} of AGENTS.md, {row['size'] / 1024:.1f} KB"
               + (" (done)" if row["done"] else "")]
        out += [f"the row above it: {around[0]}"] if around[0] else []
        out += [f"the row under it: {around[1]}"] if around[1] else []
        out += [""]
    else:
        out = [f"a task that is done: its row is in {DONE} now, {row['size'] / 1024:.1f} KB", ""]
    if row.get("file"):
        # Its text is a file: that is what a pull request for this task changes.
        out[0] += f"; its text is {row['file']}"
        if row["body"] is None:
            return out + [f"{row['file']} is not here: the row is all there is.", "", row["cells"][0] if row["cells"] else row["text"], ""]
        if row["done"]:
            out += ["The row:", row["cells"][0] if row["cells"] else "", ""]
        return out + row["body"].rstrip("\n").split("\n") + [""]
    for name, cell in zip(names, row["cells"] + [""] * 4):
        if cell:
            out += [f"{name}:", cell, ""]
    return out


def neighbours(found: list[dict], place: int) -> tuple[str, str]:
    """The titles of the rows above and under row `place` of the table (1 is
    the first); empty where there is none, and for a row that is not in it."""
    if not 1 <= place <= len(found):
        return "", ""
    return (found[place - 2]["title"] if place >= 2 else "", found[place]["title"] if place < len(found) else "")


def sizes(text: str) -> list[str]:
    parts = re.split(r"(?m)^(## .*)$", text)
    total = len(text.encode())
    out = [f"{len(parts[0].encode()) / 1024:6.1f} KB        (before the first section)"]
    for i in range(1, len(parts), 2):
        size = len(parts[i + 1].encode())
        out.append(f"{size / 1024:6.1f} KB  {100 * size / total:4.1f}%  {parts[i][3:80]}")
    found = rows(text)
    out.append(f"{total / 1024:6.1f} KB in all, about {total // 4000},000 tokens. The table has {len(found)} rows, "
               f"{sum(1 for r in found if r['done'])} of them done; the longest is {max((r['size'] for r in found), default=0) / 1024:.1f} KB")
    return out


def self_test() -> int:
    table = "\n".join([
        "# Rules", "", "text | with a bar", "", SECTION, "", "Rows that share files...", "",
        "| Task | Files | Described in | Note |", "| :--- | :--- | :--- | :--- |",
        "| **A first task since Phase 5** (`docs/phases/5-a.md`): what was done. **Still open:** the second half, "
        "and `a | b` in code. | `src/a.cpp` | `docs/phases/5-a.md` | a note |",
        "| | | | |",
        "| ~~**A task that was open**~~ **Done in Phase 7**: all of it. Still open: nothing. | `src/b.cpp` | | |",
        "| | | | |",
        "| **A third, which names no remainder** and an escaped \\| bar | `src/c.cpp` | | |",
        "",
    ])
    found = rows(table)
    filed = "\n".join([SECTION, "", "| Task | Files | Described in | Note |", "| :--- | :--- | :--- | :--- |",
                       "| **A task in a file** ([task](docs/tasks/a-task-in-a-file.md)) | | | |", "| | | | |",
                       "| ~~**One that is done**~~ **Done in Phase 9** ([task](docs/tasks/one-that-is-done.md)) | | | |", "| | | | |",
                       "| **One whose file is gone** ([task](docs/tasks/gone.md)) | | | |", ""])
    files = {"docs/tasks/a-task-in-a-file.md": "# A task in a file\n\n**A task in a file** since Phase 5.\n\n**Still open:** the "
                                               "second half.\n\n## Files\n\n`src/a.cpp`\n\n## Note\n\nA note that says still open: no.\n",
             "docs/tasks/one-that-is-done.md": "# One that is done\n\n**One that is done** was open.\n"}
    in_files = rows("\n" + filed, files.get)
    cases = [
        ("three rows, the header and the empty rows left out", len(found), 3),
        ("a row's title is its first bold words", [r["title"] for r in found],
         ["A first task since Phase 5", "A task that was open", "A third, which names no remainder"]),
        ("a struck-through row is done", [r["done"] for r in found], [False, True, False]),
        ("a bar inside a code span, or after a backslash, does not end a cell", [len(r["cells"]) for r in found], [4, 4, 4]),
        ("...and the cells are the row's own", found[0]["cells"][1:], ["`src/a.cpp`", "`docs/phases/5-a.md`", "a note"]),
        ("what is still open is read from the row's last such words", still_open(found[0]),
         "Still open:** the second half, and `a | b` in code"),
        ("a row that names no remainder says nothing", still_open(found[2]), ""),
        ("the list leaves the done rows out, and keeps each row's place in the table",
         [line[:4].strip() for line in listing(found, False) if line[:4].strip()], ["1", "3"]),
        ("...unless they are asked for", len([line for line in listing(found, True) if line[:4].strip()]), 3),
        ("a row is printed whole under the names of its cells", whole(1, found[0])[2:4],
         ["Task:", found[0]["cells"][0]]),
        ("the line is the row's line in the file", found[0]["line"] + 1, 11),
        ("a file with no such table has no rows", rows("# nothing\n\n| a | b |\n"), []),
        ("the sections are weighed, and the table's rows counted", sizes(table)[-1].split(". ", 1)[1][:38],
         "The table has 3 rows, 1 of them done; "),
        ("the file of finished rows is read as rows, its words and its header left out",
         [r["title"] for r in done_rows("# Tasks that are done\n\nWords.\n\n| Task | Files | Described in | Note |\n"
                                        "| :--- | :--- | :--- | :--- |\n" + found[1]["text"] + "\n")], ["A task that was open"]),
        ("...and such a row is printed whole with where it is, and no place in the table",
         whole(0, found[1])[0], f"a task that is done: its row is in {DONE} now, 0.1 KB"),
        ("a row with a link has its text in that file", [(r["file"], r["body"] is not None) for r in in_files],
         [("docs/tasks/a-task-in-a-file.md", True), ("docs/tasks/one-that-is-done.md", True), ("docs/tasks/gone.md", False)]),
        ("...and its title is still the row's", [r["title"] for r in in_files],
         ["A task in a file", "One that is done", "One whose file is gone"]),
        ("what is still open is read from the file's paragraphs, not from its note",
         still_open(in_files[0]), "Still open:** the second half"),
        ("the task is printed as its file, under where the file is", whole(1, in_files[0])[:3],
         ["row 1 of the table, line 6 of AGENTS.md, 0.2 KB; its text is docs/tasks/a-task-in-a-file.md", "", "# A task in a file"]),
        ("a finished one says so in its row, which is printed above the file", whole(2, in_files[1])[2:4],
         ["The row:", "~~**One that is done**~~ **Done in Phase 9** ([task](docs/tasks/one-that-is-done.md))"]),
        ("a row whose file is not there says so and is printed itself", whole(3, in_files[2])[2],
         "docs/tasks/gone.md is not here: the row is all there is."),
        ("a word is found in the file as well as in the row",
         [r["title"] for r in in_files if "second half" in r["text"]], ["A task in a file"]),
        ("the list weighs the file with the row", listing(in_files, False)[0][:14].strip(), "1   0.2 KB"),
        ("a task is printed with the rows it stands between", whole(2, in_files[1], neighbours(in_files, 2))[1:3],
         ["the row above it: A task in a file", "the row under it: One whose file is gone"]),
        ("...the first has none above it, the last none under it, and a row that is not in the table neither",
         [neighbours(in_files, 1), neighbours(in_files, 3), neighbours(in_files, 0)],
         [("", "One that is done"), ("One that is done", ""), ("", "")]),
    ]
    newer = rows(table.replace("| **A third, which names no remainder** and an escaped \\| bar |",
                               "| ~~**A third, which names no remainder**~~ **Done in Phase 642** ([phase](docs/phases/642-a.md)) |"))
    archive = done_rows("# Tasks that are done\n\n| ~~**A first task since Phase 5**~~ Done, and no phase is named. | | | |\n")
    cases += [
        ("a row that is open here and struck through on main is done since, with the phase that did it",
         [done_since(found, newer), done_since(found, found), done_since(newer, newer)], [{3: "642"}, {}, {}]),
        ("...and so is one that main has moved to the file of finished rows",
         done_since(found, [row for row in newer if row["title"] != "A first task since Phase 5"] + archive), {1: "", 3: "642"}),
        ("...but not one that main has open as well, a task opened again", done_since(found, found + archive), {}),
        ("the list marks such a row in place of what it says is still open",
         [line[:40] for line in listing(found, False, {3: "642"})][-1], "  3   0.1 KB  DONE ON MAIN in Phase 642:"),
        ("a checkout that has all of main is told nothing", behind_words(0, "", {}), []),
        ("one that is behind is told by how much, since when, which rows are done, and what to do",
         [line[:78] for line in behind_words(54, "30 November at 17:18", {15: "642", 42: "609"})],
         ["!! This checkout is 54 commit(s) behind `main`: it has `main` as it was on 30 ",
          "!! 2 task(s) that are open here are DONE ON MAIN: row(s) 15, 42. A task that i",
          "!! Before you pick a task: `git fetch origin && git merge origin/main`, and as"]),
        ("...and with no row done there it is still told to merge first", len(behind_words(3, "", {})), 2),
    ]
    failed = 0
    for name, got, wanted in cases:
        if got == wanted:
            print(f"  [ok  ] {name}")
        else:
            failed += 1
            print(f"  [FAIL] {name}\n         wanted {wanted!r}\n         got    {got!r}")
    print(f"{len(cases) - failed}/{len(cases)} pass")
    return 1 if failed else 0


def main(arguments: list[str]) -> int:
    if arguments == ["--self-test"]:
        return self_test()
    if arguments and arguments[0] in ("-h", "--help"):
        print(__doc__)
        return 0
    text = (ROOT / "AGENTS.md").read_text(encoding="utf-8")
    if arguments == ["--sizes"]:
        print("\n".join(sizes(text)))
        return 0
    found = rows(text)
    if not found:
        print(f'no table under "{SECTION}" in AGENTS.md', file=sys.stderr)
        return 1
    moved = done_rows((ROOT / DONE).read_text(encoding="utf-8")) if (ROOT / DONE).exists() else []
    everything = "--all" in arguments
    only_done = arguments == ["--done"]
    words = [a for a in arguments if a not in ("--all", "--done")]
    behind, since, gone = against_main(found)
    late = behind_words(behind, since, gone)
    if not words:
        lines = [] if only_done else listing(found, everything, gone)
        if everything or only_done:
            lines += [f"  -  {row['size'] / 1024:4.1f} KB  done  {row['title'][:110]}" for row in moved]
        open_ones = sum(1 for r in found if not r["done"]) - len(gone)
        print("\n".join(late + [""] * bool(late) + lines))
        print(f"\n{open_ones} open task(s) of {len(found)} rows; {len(moved)} finished row(s) in {DONE}. "
              "`python3 tools/tasks.py N` prints row N whole; `python3 tools/tasks.py WORD ...` finds rows, there as here.")
        if late:
            print("\n" + "\n".join(late))
        return 0

    def shown(place: int, row: dict) -> list[str]:
        """A task whole, and above it that `main` has finished it, when it has."""
        out = whole(place, row, neighbours(found, place))
        if place in gone:
            out = [f"!! {done_on_main_mark(gone[place])}: this task is finished on `main`, and this checkout is {behind} commit(s) "
                   "behind it. `git fetch origin && git merge origin/main`, and take another.", ""] + out
        return out

    if len(words) == 1 and words[0].isdigit():
        place = int(words[0])
        if not 1 <= place <= len(found):
            print(f"the table has rows 1 to {len(found)}", file=sys.stderr)
            return 1
        print("\n".join(shown(place, found[place - 1])))
        return 0
    hits = [(place, row) for place, row in list(enumerate(found, 1)) + [(0, row) for row in moved]
            if all(word.lower() in row["text"].lower() for word in words)]
    if not hits:
        print("no row has " + " and ".join(repr(w) for w in words), file=sys.stderr)
        return 1
    if len(hits) == 1:
        print("\n".join(shown(*hits[0])))
        return 0
    for place, row in hits:
        mark = done_on_main_mark(gone[place]) + ": " if place in gone else "done " if row["done"] else ""
        print(f"{place or '-':>3}  {row['size'] / 1024:4.1f} KB  {mark}{row['title'][:110]}")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
