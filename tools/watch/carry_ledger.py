#!/usr/bin/env python3
"""Carry a pull request whose conflict is in a ledger that may only fall.

    git merge --no-ff --no-commit origin/prN       # stops: conflict in tests/computed/ledger.txt
    python3 tools/watch/carry_ledger.py origin/prN tests/computed/ledger.txt   # resolves it, or refuses
    git add tests/computed/ledger.txt && git commit

(AGENTS.md, "Working together", "Carried".) A ledger is the list of what this
engine still answers differently from its references: one entry a line under
a head of `#` lines (tests/computed/ledger.txt, tests/computed/style-ledger.txt,
tests/selectors/ledger.txt, tests/wpt-reftests/ledger.txt). A lane writes it
from a run and nobody types it; it may only fall. Two pull requests that each
mend something take different lines out of it, and both rewrite the count in
its head: git stops there, and there is nothing to decide.

On 5 December 2026 #817 stood so for six hours. It had taken twenty answers
out of tests/computed/ledger.txt (193 disagreements to 173); #818 and #809
landed and took out 110 others (to 83). Its agent's turn had ended, it went
back at 13:51 UTC, and `watch.sh full` could carry a conflict in the table
"Open tasks" and nothing else.

What the pull request did to the ledger is read from its own diff against the
commit it left `main` at, and is done again to the ledger as it is here:

- every entry it took out is taken out here (one that is gone here already
  was mended twice, and is said);
- the count in the head is written again, as the number of entries that are
  left, when the head has one: a number that was the count of entries on all
  three sides, in a line that is otherwise the same.

It refuses, and writes nothing, when the pull request added an entry (a
disagreement that is recorded is a judgement, and its agent's), when it
changed the head in any other way, when the count cannot be told from the
other numbers of its line, or when the file has no such head and entries.

This does not run the engine. That the ledger is exact on the lot is said by
the lane (`make diff-computed`, `make diff-style-api`, `make diff-selectors`,
`make reftests`), which CI runs on the lot's head and the landing session in
its sandbox before the lot lands. A lane that says otherwise means the two
changes touch each other, and that is the agent's: the carry is taken out
again and the pull request stays back.

    python3 tools/watch/carry_ledger.py --check ONTO origin/prN FILE...

asks only, with no merge begun and nothing written.
"""

from __future__ import annotations

import re
import subprocess
import sys
import tempfile
from pathlib import Path

NUMBER = re.compile(r"\d[\d,]*")


class Refused(Exception):
    """Why the conflict is not one this tool carries."""


def git(*arguments: str, cwd: str | None = None) -> str:
    return subprocess.run(["git", *arguments], cwd=cwd, check=True, capture_output=True, text=True).stdout


def show(commit: str, path: str, cwd: str | None = None) -> str:
    try:
        return git("show", f"{commit}:{path}", cwd=cwd)
    except subprocess.CalledProcessError:
        raise Refused(f"{path} is not in {commit[:12]}") from None


def parts(text: str) -> tuple[list[str], list[str]]:
    """The head (`#` lines and blank ones) and the entries, each in order."""
    head, entries = [], []
    for line in text.splitlines():
        (head if not line.strip() or line.startswith("#") else entries).append(line)
    return head, entries


def number(text: str) -> int:
    return int(text.replace(",", ""))


def count_place(base_head: list[str], their_head: list[str], n_base: int, n_theirs: int) -> tuple[int, int] | None:
    """Where the count stands in the head: (line, which number of that line);
    None when the pull request left the head as it was.

    The pull request may have changed one thing in the head: a number that
    was the count of entries before it, and is the count of entries after it.
    """
    if base_head == their_head:
        return None
    if len(base_head) != len(their_head):
        raise Refused("it changed the head of the ledger by more than its count (lines were added or taken out)")
    place = None
    for index, (before, after) in enumerate(zip(base_head, their_head)):
        if before == after:
            continue
        if NUMBER.sub("#", before) != NUMBER.sub("#", after):
            raise Refused(f"it changed the head of the ledger in words, not only in its count: {after.strip()[:80]!r}")
        changed = [(k, a, b) for k, (a, b) in enumerate(zip(NUMBER.findall(before), NUMBER.findall(after))) if a != b]
        if len(changed) != 1 or place is not None:
            raise Refused(f"it changed more than one number in the head of the ledger: {after.strip()[:80]!r}")
        k, a, b = changed[0]
        if number(a) != n_base or number(b) != n_theirs:
            raise Refused(f"the number it changed in the head ({a} to {b}) is not the count of entries "
                          f"({n_base} before it, {n_theirs} after it)")
        place = (index, k)
    return place


def resolve(base: str, ours: str, theirs: str) -> tuple[str, str]:
    """The ledger as it is here with what the pull request did to it; and one line that says what was done."""
    base_head, base_entries = parts(base)
    our_head, our_entries = parts(ours)
    their_head, their_entries = parts(theirs)
    if not base_entries or not base_head:
        raise Refused("it has no head of `#` lines over entries at the commit the pull request left main at: not a ledger")
    was = set(base_entries)
    added = [entry for entry in their_entries if entry not in was]
    if added:
        raise Refused(f"it adds {len(added)} entr{'y' if len(added) == 1 else 'ies'} to the ledger "
                      f"({added[0][:70]!r}{', ...' if len(added) > 1 else ''}): a disagreement that is recorded "
                      "is its agent's to say, not the landing session's")
    stays = set(their_entries)
    out = [entry for entry in base_entries if entry not in stays]
    if not out:
        raise Refused("it takes no entry out of the ledger: what conflicts is something else")
    here = set(our_entries)
    gone = [entry for entry in out if entry not in here]
    taken = set(out)
    left = [entry for entry in our_entries if entry not in taken]
    place = count_place(base_head, their_head, len(base_entries), len(their_entries))
    head = list(our_head)
    counted = ""
    if place is not None:
        index, k = place
        if len(our_head) != len(base_head) or NUMBER.sub("#", our_head[index]) != NUMBER.sub("#", base_head[index]):
            raise Refused("the head of the ledger here is not the one the pull request began from: the line of the count cannot be found")
        numbers = list(NUMBER.finditer(our_head[index]))
        if number(numbers[k].group(0)) != len(our_entries):
            raise Refused(f"the count in the head here ({numbers[k].group(0)}) is not the number of entries here ({len(our_entries)})")
        new = f"{len(left):,}" if "," in numbers[k].group(0) else str(len(left))
        head[index] = our_head[index][:numbers[k].start()] + new + our_head[index][numbers[k].end():]
        counted = f"; the count in its head is {len(left)}, was {len(our_entries)}"
    # The file as it is here, line for line, without the entries taken out and with the head's one line.
    lines, at = [], 0
    for line in ours.splitlines():
        if not line.strip() or line.startswith("#"):
            lines.append(head[at]); at += 1
        elif line not in taken:
            lines.append(line)
    text = "\n".join(lines) + ("\n" if ours.endswith("\n") else "")
    said = (f"{len(out)} entr{'y' if len(out) == 1 else 'ies'} the pull request took out "
            f"{'is' if len(out) == 1 else 'are'} taken out here"
            + (f" ({len(gone)} of them gone here already)" if gone else "")
            + f": {len(our_entries)} entries were here, {len(left)} are left{counted}")
    return text, said


def carry(ref: str, paths: list[str], onto: str = "HEAD", write: bool = True, cwd: str | None = None) -> list[str]:
    base = git("merge-base", onto, ref, cwd=cwd).strip()
    done = []
    for path in paths:
        try:
            text, said = resolve(show(base, path, cwd), show(onto, path, cwd), show(ref, path, cwd))
        except Refused as why:
            raise Refused(f"{path}: {why}") from None
        done.append((path, text, said))
    for path, text, said in done:          # nothing is written unless every file can be
        if write:
            (Path(cwd or ".") / path).write_text(text, encoding="utf-8")
    return [f"{path}: {said}" for path, _, said in done]


def self_test() -> int:
    head = ["# What the engine answers differently. One entry a line.",
            "# 200 cases, 2,646 graded answers, 36 excluded, {n} disagreements, 0 unanswered",
            "#"]

    def ledger(entries: list[str], n: int | None = None, top: list[str] | None = None) -> str:
        return "\n".join([line.format(n=len(entries) if n is None else n) for line in (top or head)] + entries) + "\n"

    all_ = [f"case-{i:04d} :: q:e" for i in range(1, 37)]
    ours = [e for e in all_ if e not in all_[0:6]]                 # main took six out
    theirs = [e for e in all_ if e not in all_[10:14]]             # the pull request took four others out
    both = [e for e in ours if e not in all_[10:14]]
    big = [f"case-{i:04d} :: q:e" for i in range(1, 1037)]

    def refusal(base: str, here: str, there: str) -> str:
        try:
            resolve(base, here, there)
        except Refused as why:
            return str(why)
        return "carried"

    checks = [
        ("main took six entries out and the pull request four others: both are out, and the count is what is left",
         resolve(ledger(all_), ledger(ours), ledger(theirs))[0], ledger(both)),
        ("...and what was done is said in one line",
         resolve(ledger(all_), ledger(ours), ledger(theirs))[1],
         "4 entries the pull request took out are taken out here: 30 entries were here, 26 are left; the count in its head is 26, was 30"),
        ("an entry the pull request took out that is gone here already was mended twice: said, and the count is right",
         resolve(ledger(all_), ledger(ours), ledger([e for e in all_ if e not in all_[4:8]]))[1],
         "4 entries the pull request took out are taken out here (2 of them gone here already): 30 entries were here, 28 are left; "
         "the count in its head is 28, was 30"),
        ("a ledger whose head has no count (the reftests'): the entries alone",
         resolve(ledger(all_, top=head[:1]), ledger(ours, top=head[:1]), ledger(theirs, top=head[:1])),
         (ledger(both, top=head[:1]), "4 entries the pull request took out are taken out here: 30 entries were here, 26 are left")),
        ("a count written with a comma stays written so",
         resolve(ledger(big).replace("1036 dis", "1,036 dis"), ledger(big[6:]).replace("1030 dis", "1,030 dis"),
                 ledger(big[:10] + big[14:]).replace("1032 dis", "1,032 dis"))[0].splitlines()[1],
         "# 200 cases, 2,646 graded answers, 36 excluded, 1,026 disagreements, 0 unanswered"),
        ("the pull request added an entry: refused, a recorded disagreement is its agent's",
         refusal(ledger(all_), ledger(ours), ledger(theirs + ["case-0099 :: q:new"]))[:31], "it adds 1 entry to the ledger ("),
        ("it changed the head in words: refused",
         refusal(ledger(all_), ledger(ours), ledger(theirs).replace("One entry a line", "One entry per line"))[:50],
         "it changed the head of the ledger in words, not on"),
        ("it changed another number of the head too: refused",
         refusal(ledger(all_), ledger(ours), ledger(theirs).replace("36 excluded", "35 excluded"))[:52],
         "it changed more than one number in the head of the l"),
        ("the number it changed is not the count of entries: refused",
         refusal(ledger(all_, n=40), ledger(ours), ledger(theirs, n=36))[:40], "the number it changed in the head (40 to"),
        ("the count here is not the number of entries here: refused",
         refusal(ledger(all_), ledger(ours, n=31), ledger(theirs))[:34], "the count in the head here (31) is"),
        ("it took nothing out: what conflicts is something else, refused",
         refusal(ledger(all_), ledger(ours), ledger(all_))[:38], "it takes no entry out of the ledger: w"),
        ("a file that is no ledger: refused",
         refusal("int main() {}\n", "int main() { return 0; }\n", "int main() { return 1; }\n")[:22], "it has no head of `#` "),
    ]
    # In a repository: the merge stops, the tool resolves, and nothing is written when one of two files is refused.
    with tempfile.TemporaryDirectory() as tmp:
        def g(*arguments: str) -> str:
            return git("-c", "user.name=t", "-c", "user.email=t@example.invalid", *arguments, cwd=tmp)
        g("init", "-q", "-b", "main")
        (Path(tmp) / "tests").mkdir()
        one, two = Path(tmp) / "tests" / "ledger.txt", Path(tmp) / "tests" / "style-ledger.txt"
        one.write_text(ledger(all_)); two.write_text(ledger(all_)); g("add", "-A"); g("commit", "-q", "-m", "base")
        g("checkout", "-q", "-b", "pr")
        one.write_text(ledger(theirs)); two.write_text(ledger(theirs + ["case-0099 :: q:new"], n=33)); g("commit", "-q", "-am", "theirs")
        g("checkout", "-q", "main")
        one.write_text(ledger(ours)); two.write_text(ledger(ours)); g("commit", "-q", "-am", "ours")
        merged = subprocess.run(["git", "-c", "user.name=t", "-c", "user.email=t@example.invalid", "merge", "--no-ff", "--no-commit", "pr"],
                                cwd=tmp, capture_output=True, text=True)
        try:
            carry("pr", ["tests/ledger.txt", "tests/style-ledger.txt"], cwd=tmp)
            both_files = "carried"
        except Refused as why:
            both_files = str(why)[:46]
        checks += [
            ("in a repository: git stops at the ledger", merged.returncode != 0 and "<<<<<<<" in one.read_text(), True),
            ("...two files, one of them refused: the refusal names it, and nothing is written to either",
             (both_files, "<<<<<<<" in one.read_text()), ("tests/style-ledger.txt: it adds 1 entry to the", True)),
            ("...the one file alone: resolved where it stands, and `--check` writes nothing",
             (carry("pr", ["tests/ledger.txt"], onto="HEAD", write=False, cwd=tmp)[0][:35], "<<<<<<<" in one.read_text(),
              carry("pr", ["tests/ledger.txt"], cwd=tmp)[0][:35], one.read_text()),
             ("tests/ledger.txt: 4 entries the pul", True, "tests/ledger.txt: 4 entries the pul", ledger(both))),
        ]
    failed = 0
    for what, got, want in checks:
        ok = got == want
        failed += not ok
        print(f"  [{'ok  ' if ok else 'FAIL'}] {what}")
        if not ok:
            print(f"         wanted {want!r}\n         got    {got!r}")
    print(f"carry_ledger --self-test: {len(checks) - failed} of {len(checks)} passed")
    return 1 if failed else 0


def main(arguments: list[str]) -> int:
    if arguments == ["--self-test"]:
        return self_test()
    check = arguments[:1] == ["--check"]
    if check:
        arguments = arguments[1:]
    if len(arguments) < (3 if check else 2):
        print(__doc__)
        return 2
    onto, (ref, *paths) = (arguments[0], arguments[1:]) if check else ("HEAD", arguments)
    try:
        for line in carry(ref, paths, onto=onto, write=not check):
            print(line)
    except Refused as why:
        print(f"carry_ledger: not carried. {why}")
        return 1
    except subprocess.CalledProcessError as error:
        print(f"carry_ledger: git failed: {(error.stderr or '').strip()[:200]}")
        return 2
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
