#!/usr/bin/env python3
"""Carry a pull request whose conflict is in lines of a document that each side changed in place.

    git merge --no-ff --no-commit origin/prN        # stops: conflict in README.md
    python3 tools/watch/carry_lines.py README.md    # resolves it, or refuses
    git add README.md && git commit

(AGENTS.md, "Working together", "Carried".) `README.md` has a table whose
rows are one line each, and five of them stand under one another: the lanes
that compare this engine's answers with two references, each with the
number its ledger has ("**2,646 answers graded, 54 disagree**"). A pull
request that mends an answer rewrites the row of its lane. Two that mend
answers of different lanes rewrite neighbouring lines, and git calls
neighbouring lines a conflict, though no line was changed by both.

On 6 December 2026 #838 had rewritten three of those rows. It was finished
at 04:56 UTC and waited through three watches: #848, then #837 and #817,
then #864 each landed first and changed a row beside its three, and each
time its agent's turn had ended or it had to merge `main` once more for a
line it had not touched. `tools/watch/carry_ledger.py` carried the ledgers
and nothing carried the rows.

What is done: the file is read as it was where the two sides parted (stage
1 of the index), as it is here (stage 2) and as the pull request has it
(stage 3). When the three have the same number of lines, each line is taken
from the side that changed it; a line that both changed to the same text is
that text.

It refuses, and writes nothing, when a line was changed by both sides to
different texts (that is a conflict, and the agent's), when a side added or
took out a line (the lines no longer stand beside their own), and for any
file that is not `README.md` or `ROADMAP.md`: a conflict in code is never
the landing session's, and a line of code taken from each side is a program
nobody wrote.

It does not check what the lines say. After it, `python3
tools/ci/check_numbers.py` holds README's rows against the ledgers, and the
lanes say whether the ledgers are exact: `watch.sh full` runs the first, CI
and the sandbox the others.
"""
from __future__ import annotations

import subprocess
import sys

DOCUMENTS = ("README.md", "ROADMAP.md")


class Refused(Exception):
    pass


def merge_lines(base: list[str], ours: list[str], theirs: list[str]) -> tuple[list[str], int, int, int]:
    """The lines merged, and how many were taken from the pull request, kept
    from here, and changed by both to one text."""
    if not len(base) == len(ours) == len(theirs):
        raise Refused(f"a side added or took out lines ({len(base)} where the two parted, {len(ours)} here, "
                      f"{len(theirs)} in the pull request): the lines no longer stand beside their own")
    out, taken, kept, both = [], 0, 0, 0
    for number, (was, here, there) in enumerate(zip(base, ours, theirs), 1):
        if here == there:
            out.append(here)
            both += here != was
        elif here == was:
            out.append(there)
            taken += 1
        elif there == was:
            out.append(here)
            kept += 1
        else:
            raise Refused(f"line {number} was changed by both sides, to different texts: "
                          f"here {here[:70]!r}, in the pull request {there[:70]!r}")
    return out, taken, kept, both


def stage(number: int, path: str) -> list[str]:
    done = subprocess.run(["git", "show", f":{number}:{path}"], capture_output=True, text=True)
    if done.returncode != 0:
        raise Refused(f"{path} is not in conflict here (no stage {number} of it in the index)")
    return done.stdout.split("\n")


def carry(path: str) -> tuple[list[str], str]:
    """The file's lines as they are to be written, and what was done. Writes nothing."""
    if path not in DOCUMENTS:
        raise Refused(f"{path} is not one of {', '.join(DOCUMENTS)}: a conflict anywhere else is its agent's")
    lines, taken, kept, both = merge_lines(stage(1, path), stage(2, path), stage(3, path))
    return lines, (f"{path}: {taken} line(s) taken from the pull request, {kept} kept as they are here"
                   + (f", {both} that both changed to the same text" if both else "")
                   + "; no line was changed by both to different texts")


def self_test() -> int:
    base = ["a", "row one 74", "row two 69", "row three 498", "row four 1,119", "z"]
    ours = ["a", "row one 74", "row two 28", "row three 498", "row four 908", "z"]
    theirs = ["a", "row one 67", "row two 69", "row three 482", "row four 1,119", "z"]

    def refuses(*sides: list[str]) -> str:
        try:
            merge_lines(*sides)
        except Refused as why:
            return str(why)[:44]
        return "merged"

    cases = [
        ("neighbouring rows, each changed by one side: each from its side (#838, 6 December)",
         merge_lines(base, ours, theirs), (["a", "row one 67", "row two 28", "row three 482", "row four 908", "z"], 2, 2, 0)),
        ("nothing changed there: as it is here", merge_lines(base, ours, base)[0], ours),
        ("nothing changed here: as the pull request has it", merge_lines(base, base, theirs)[0], theirs),
        ("a line both changed to the same text is that text, and is counted",
         merge_lines(base, ["a2"] + ours[1:], ["a2"] + theirs[1:])[1:], (2, 2, 1)),
        ("a line both changed, to different texts: refused",
         refuses(base, ours, theirs[:2] + ["row two 66"] + theirs[3:]), "line 3 was changed by both sides, to differe"),
        ("a line added on one side: refused", refuses(base, ours + ["more"], theirs), "a side added or took out lines (6 where the "),
        ("a line taken out on the other: refused", refuses(base, ours, theirs[:-1]), "a side added or took out lines (6 where the "),
    ]
    failed = 0
    for what, got, want in cases:
        if got != want:
            print(f"  FAIL  {what}: {got!r}, not {want!r}")
            failed += 1
    try:
        carry("src/a.cpp")
        print("  FAIL  a file that is no document: carried")
        failed += 1
    except Refused:
        pass
    in_git = in_a_repository(base, ours, theirs)
    for what, got, want in in_git:
        if got != want:
            print(f"  FAIL  {what}: {got!r}, not {want!r}")
            failed += 1
    print(f"carry_lines --self-test: {len(cases) + 1 + len(in_git)} case(s), {failed} failure(s)")
    return 1 if failed else 0


def in_a_repository(base: list[str], ours: list[str], theirs: list[str]) -> list[tuple]:
    """The same three texts as a real conflict in a real repository: what
    git leaves in the index is what `stage` reads, and the file is written
    as this script is run from a command line. Until 7 December 2026 only
    `merge_lines` had cases, and the one run against an index was by hand
    (#838's head of 6 December, in the sandbox)."""
    import atexit
    import os
    import shutil
    import tempfile

    script = os.path.abspath(__file__)
    quiet = {"capture_output": True, "text": True}

    def world(their_readme: list[str], code: bool = False):
        root = tempfile.mkdtemp(prefix="carry_lines.")
        atexit.register(shutil.rmtree, root, ignore_errors=True)
        env = dict(os.environ, GIT_AUTHOR_NAME="t", GIT_AUTHOR_EMAIL="t@t", GIT_COMMITTER_NAME="t", GIT_COMMITTER_EMAIL="t@t")

        def git(*args: str):
            return subprocess.run(["git", "-C", root, *args], env=env, **quiet)

        def write(name: str, lines: list[str]):
            os.makedirs(os.path.dirname(os.path.join(root, name)) or root, exist_ok=True)
            with open(os.path.join(root, name), "w") as file:
                file.write("\n".join(lines) + "\n")

        git("init", "-q", "-b", "main")
        write("README.md", base)
        write("src/a.cpp", base)
        git("add", "-A"); git("commit", "-q", "-m", "base")
        git("checkout", "-q", "-b", "pr")
        write("README.md", their_readme)
        if code:
            write("src/a.cpp", theirs)
        git("add", "-A"); git("commit", "-q", "-m", "the pull request")
        git("checkout", "-q", "main")
        write("README.md", ours)
        if code:
            write("src/a.cpp", ours)
        git("add", "-A"); git("commit", "-q", "-m", "main moved")
        merged = git("merge", "--no-ff", "--no-commit", "pr")
        return root, merged.returncode, git

    def run(root: str, *names: str):
        done = subprocess.run([sys.executable, "-B", script, *names], cwd=root, **quiet)
        return done.returncode, (done.stdout + done.stderr).strip()

    def read(root: str, name: str) -> str:
        with open(os.path.join(root, name)) as file:
            return file.read()

    out = []
    root, rc, git = world(theirs)
    out.append(("in a repository: neighbouring lines are a conflict to git", rc != 0 and "<<<<<<<" in read(root, "README.md"), True))
    code, said = run(root, "README.md")
    out.append(("...and are carried: status 0, and what was done is said",
                (code, said), (0, "README.md: 2 line(s) taken from the pull request, 2 kept as they are here; "
                                  "no line was changed by both to different texts")))
    out.append(("...the file has each line from the side that changed it, and its last newline",
                read(root, "README.md"), "a\nrow one 67\nrow two 28\nrow three 482\nrow four 908\nz\n"))
    git("add", "README.md")
    out.append(("...and git commits the merge", git("commit", "-q", "-m", "carried").returncode, 0))

    root, rc, git = world(theirs[:2] + ["row two 66"] + theirs[3:])
    before = read(root, "README.md")
    code, said = run(root, "README.md")
    out.append(("a line both changed, in a repository: status 1, the reason, and the file as git left it",
                (code, said.startswith("carry_lines: refused, nothing written: line 3 was changed by both sides"), read(root, "README.md") == before),
                (1, True, True)))

    root, rc, git = world(theirs, code=True)
    before = read(root, "README.md")
    code, said = run(root, "README.md", "src/a.cpp")
    out.append(("a document and a file of code together: refused, and the document is not written either",
                (code, "src/a.cpp is not one of README.md, ROADMAP.md" in said, read(root, "README.md") == before), (1, True, True)))

    root, rc, git = world(theirs)
    run(root, "README.md"); git("add", "README.md"); git("commit", "-q", "-m", "carried")
    code, said = run(root, "README.md")
    out.append(("a file that is not in conflict: refused", (code, "is not in conflict here" in said), (1, True)))
    return out


def main(argv: list[str]) -> int:
    if argv == ["--self-test"]:
        return self_test()
    if not argv:
        sys.exit(__doc__.split("\n\n")[1])
    try:
        done = [(path, *carry(path)) for path in argv]      # all of them, or none written
    except Refused as why:
        print(f"carry_lines: refused, nothing written: {why}")
        return 1
    for path, lines, said in done:
        with open(path, "w") as file:
            file.write("\n".join(lines))
        print(said)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
