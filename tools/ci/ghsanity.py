#!/usr/bin/env python3
"""Check text on its way to GitHub, and mend the shape that breaks the read back.

    python3 tools/ci/ghsanity.py --check FILE [FILE…]   # exit 1 with the sites listed
    python3 tools/ci/ghsanity.py --check-stdin          # a body about to be posted
    python3 tools/ci/ghsanity.py --check-diff [REF]     # only the lines this branch adds
    python3 tools/ci/ghsanity.py --mend FILE            # rewrite FILE in place, invisibly
    python3 tools/ci/ghsanity.py --self-test            # the shapes, on fixed text; no network

Why this exists. #1670 made the tools able to *read* a response GitHub returns
unparseable. This is the write side: text that holds a backslash immediately
followed by the letter u has, twice on 29 December 2026, made GitHub hand back JSON
that no client could parse -- once from a committed test fixture, which poisoned this
repository's own pull-request files payload and disabled `check_pr.py merge 1670`
against it, and once from a board comment about the outage, which blinded the board
again for a few minutes until it was mended. In both cases the text was written by
somebody trying to describe or test the problem.

Why the rule is "any backslash before u", and not something cleverer. The obvious
rule is parity: an escaped backslash (`\\`) followed by a literal `u` is ordinary
text, so only an odd run of backslashes should matter. That is what I wrote in the
finding for #1670, and I was wrong -- the comment that broke the board that evening
carried an *even* run, which my own scan had just graded safe. A third case, a body
holding one backslash before `u` followed by four non-hex letters, came back readable.
Three samples, three different outcomes, and the layer that decides is GitHub's
serializer, which I cannot see from here. So this tool does not predict: **any
backslash before `u` whose tail is not four hex digits is reported**, because that is
the only rule consistent with everything observed, and because being unable to
predict which one breaks is a reason to send none.

What mending does, and why it is safe to accept. `mend()` puts a zero-width space
between the backslash and the `u`. Rendered, the text is identical; the bytes differ
by one invisible character, which is why this is offered for *outbound* text and not
sprayed across the repository. It is exactly the repair that cleared the two poisoned
objects on 29 December, done through the API rather than by deleting anyone's words.
"""

from __future__ import annotations

import argparse
import json
import re
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]

# A backslash (however many in a row) immediately followed by `u`, where what comes
# next is not a four-digit hex escape. The tail check keeps ordinary prose about a
# real escape (`\u00e9`, `\u2028`) out of the report: that shape is what a JSON
# parser expects and GitHub has never broken on it.
SITE = re.compile(r"(\\+)u(?![0-9a-fA-F]{4})")
SEPARATOR = "\u200b"          # zero-width space: renders as nothing


def scan(text: str) -> list[dict]:
    """Every hazardous site: its offset, the run length, and enough context to find it."""
    found = []
    for match in SITE.finditer(text):
        start = max(0, match.start() - 44)
        found.append({
            "at": match.start(),
            "backslashes": len(match.group(1)),
            "parity": "odd" if len(match.group(1)) % 2 else "even",
            "tail": text[match.end():match.end() + 6],
            "context": text[start:match.end() + 6].replace("\n", " "),
        })
    return found


def mend(text: str) -> str:
    """Put a zero-width space after each hazardous backslash run."""
    return SITE.sub(lambda m: m.group(1) + SEPARATOR + "u", text)


def is_mended(text: str) -> bool:
    """True when the text already carries separators where this tool would put them."""
    return not scan(text)


def report_file(path: str, text: str) -> int:
    sites = scan(text)
    if not sites:
        return 0
    print(f"{path}: {len(sites)} hazardous site(s)")
    for site in sites[:12]:
        print(f"  char {site['at']:8d}  {site['backslashes']} backslash(es) ({site['parity']}) "
              f"before u, tail {site['tail']!r}")
        print(f"     ...{site['context']}...")
    if len(sites) > 12:
        print(f"  ... and {len(sites) - 12} more")
    return len(sites)


def hunk_start(header: str) -> int:
    """The line number the first added line of a diff hunk carries.

    `@@ -a,b +c,d @@` puts the removed side first, and reading that field for a
    brand-new file reports line 0, which is a real address in no editor. The `+c,d`
    side is the one that matches the file as it will exist."""
    for part in header.split():
        if part.startswith("+"):
            return int(part[1:].split(",")[0])
    return 0



def added_lines(ref: str) -> list[tuple[str, int, str]]:
    """(file, line number, text) for every line this checkout adds against `ref`.

    The patch body of a pull request is what the files API echoes back, and only the
    lines a change adds or the context lines around them can put a hazardous sequence
    in front of a reader. Existing documents are left to their authors: this repository
    has 41 files that already discuss the backslash-u escape in prose, and a check that fails on all
    of them is noise, not a guard."""
    diff = subprocess.run(("git", "diff", "--unified=0", ref), cwd=ROOT,
                          capture_output=True, text=True)
    if diff.returncode != 0:
        sys.exit(f"ghsanity: git diff {ref} failed: {diff.stderr.strip()[:200]}")
    out, name, number = [], "", 0
    for line in diff.stdout.splitlines():
        if line.startswith("+++ "):
            name = line[4:].strip()
            if name.startswith("b/"):
                name = name[2:]
        elif line.startswith("@@ "):
            number = hunk_start(line)
        elif line.startswith("+") and not line.startswith("+++"):
            out.append((name, number, line[1:]))
            number += 1
        elif not line.startswith("-"):
            number += 1
    return out


def self_test() -> int:
    print("ghsanity --self-test")
    B = chr(92)
    good = []

    def want(name: str, text: str, count: int):
        got = len(scan(text))
        ok = got == count
        good.append(ok)
        print(f"  {'ok  ' if ok else 'FAIL'}  {name:52s} found={got} want={count}")

    want("plain prose is clean", "a sentence about JSON, nothing else", 0)
    # The two shapes that actually broke a read on 29 December.
    want("odd run before u, non-hex tail (the fixture)", '{"b": "x ' + B * 7 + 'u00) y"}', 1)
    want("even run before u, non-hex tail (the board note)", '{"b": "x ' + B * 2 + 'u00` y"}', 1)
    # A real four-hex escape is what a parser expects; not a site.
    want("a genuine escape is left alone", "see " + B + "u00e9 for the accent", 0)
    want("four hex letters, lowercase", "see " + B + "u2028 for the separator", 0)
    # Something like the body of this very pull request: backslash + u + non-hex.
    want("one backslash before u, non-hex tail", "prose about " + B + "uXXXX escapes", 1)
    # mend() must clear every site and change nothing visible.
    for sample in ('a ' + B * 7 + 'u00 b', 'a ' + B * 2 + 'u00` b', 'a ' + B + 'uXXXX b'):
        mended = mend(sample)
        good.append(len(scan(mended)) == 0 and mended.replace(SEPARATOR, "") == sample)
    good.append(len(scan(mended)) == 0)
    print(f"  {'ok  ' if good[-1] else 'FAIL'}  {'mend clears and is invisible when stripped':52s}")
    heads = [hunk_start("@@ -0,0 +1,3 @@"), hunk_start("@@ -42,7 +8,9 @@"),
             hunk_start("@@ -1 +1,2 @@")]
    good.append(heads == [1, 8, 1])
    print(f"  {'ok  ' if heads == [1, 8, 1] else 'FAIL'}  "
          f"{'hunk header reads the added side':52s} {heads}")
    good.append(SEPARATOR in mend("a " + B + "uZZ b"))
    print(f"  {'ok  ' if good[-1] else 'FAIL'}  {'mend writes the separator after the run':52s}")
    failed = good.count(False)
    print(f"ghsanity --self-test: {len(good) - failed}/{len(good)} checks pass")
    return 1 if failed else 0


def main(argv: list[str]) -> int:
    parser = argparse.ArgumentParser(add_help=False)
    parser.add_argument("--check", action="store_true")
    parser.add_argument("--check-stdin", action="store_true")
    parser.add_argument("--check-diff", nargs="?", const="origin/main")
    parser.add_argument("--mend", metavar="FILE")
    parser.add_argument("--self-test", action="store_true")
    parser.add_argument("--json", action="store_true")
    parser.add_argument("files", nargs="*")
    if "--self-test" in argv:
        return self_test()
    arguments = parser.parse_args(argv[1:])
    if arguments.mend:
        path = Path(arguments.mend)
        text = path.read_text(encoding="utf-8")
        sites = scan(text)
        path.write_text(mend(text), encoding="utf-8")
        print(f"ghsanity: {arguments.mend}: mended {len(sites)} site(s)")
        return 0
    if arguments.check_stdin:
        text = sys.stdin.read()
        sites = scan(text)
        if arguments.json:
            print(json.dumps(sites))
        else:
            print(f"ghsanity: stdin: {len(sites)} hazardous site(s)"
                  if sites else "ghsanity: stdin is safe to post")
            for site in sites:
                print(f"  char {site['at']}: {site['backslashes']} ({site['parity']}) before u, "
                      f"tail {site['tail']!r}")
        return 1 if sites else 0
    if arguments.check_diff:
        total = 0
        for name, number, line in added_lines(arguments.check_diff):
            for site in scan(line):
                total += 1
                print(f"{name}:{number}: hazardous backslash-before-u ({site['backslashes']}, "
                      f"{site['parity']}), tail {site['tail']!r}")
                print(f"    +{line[:110]}")
        if total:
            print(f"ghsanity: {total} hazardous site(s) in the lines added against {arguments.check_diff}.")
            print("Text that reaches the API this way comes back in a JSON field, and a body that")
            print("carries it has made GitHub return unreadable JSON: put a space in the prose,")
            print("say 'backslash-u', or run `python3 tools/ci/ghsanity.py --mend FILE`.")
            return 1
        print(f"ghsanity: lines added against {arguments.check_diff} carry no hazardous sequence")
        return 0
    paths = arguments.files
    if not paths:
        parser.print_usage(sys.stderr)
        print("ghsanity: name the file(s) to check, or use --check-stdin for a body about to be "
              "posted, or --check-diff for the lines this branch adds.", file=sys.stderr)
        return 2
    total = 0
    for raw in paths:
        path = Path(raw)
        if path.is_dir():
            for child in sorted(path.rglob("*")):
                if child.is_file():
                    total += report_file(str(child), child.read_text(encoding="utf-8", errors="replace"))
        else:
            total += report_file(raw, path.read_text(encoding="utf-8", errors="replace"))
    print(f"ghsanity: {total} hazardous site(s) across {len(paths)} argument(s)")
    return 1 if total else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
