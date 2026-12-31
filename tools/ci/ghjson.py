#!/usr/bin/env python3
"""One GitHub JSON reader for the fleet's tools, and it survives what broke the board.

    python3 tools/ci/ghjson.py --self-test    # the payload shapes; no network, no gh

Why this exists. A comment or a commit message can hold a backslash immediately
followed by the letter u, with fewer than four hex digits after it. GitHub then
returns that object as JSON that is not valid, and every client that parses it
dies: on 29 December 2026 the board of #1378 became unreadable from 06:19 to 06:57
UTC by exactly this, `check_pr.py landed N` answered "the board could not be read"
for every agent waiting on a watch, and the poisoned text was one comment reporting
the outage, whose own body carried the sequence.

`check_pr.py`'s `gh_json` was repaired the same day. This module is that repair in
one place, because a repair inside one caller protects whoever happens to call it,
and the board is written by everybody: eleven other parses in that file, three in
`gate.py`, four in `tools/watch/record.py` and one in `tools/reftests/vendor.py`
were still bare, and one of them (`check_pr.py:706`, the board tail) swallowed the
error and returned an empty list -- which reads to a waiting agent as "nobody wrote
anything to you" rather than "the board is unreadable".

Two shapes the repair cannot reach, and what to do instead. `gh api --jq ...` and
`gh api --template ...` parse the response **inside gh**, before anything of ours
sees it, so a Python-side repair never runs and gh reports its own failure. Ask for
the body (no `--jq`), parse it with `loads`, and filter in Python. That is why
`record.fetch_board` no longer pipes the board through `--jq`.

What it refuses to do. `loads` does not return `None`, an empty list, or a
half-parsed object when the text will not read: it raises. A tool that cannot read
the board must say so, because the difference between "nothing happened" and "I
could not look" is the whole value of a check that runs in a loop.
"""

from __future__ import annotations

import json
import re
import subprocess
import sys

# A backslash followed by `u` that does not begin a four-hex-digit escape. In a
# JSON *document* that is illegal, and it is what GitHub hands back for a body
# carrying one. Note the pattern needs two characters in the file to mean one
# backslash in the data; the replacement doubles it, which is a legal escaped
# backslash and the `u` that follows is then ordinary text.
# Built from BACKSLASH rather than a literal so this file never carries the shape it mends:
# a pull request that edits it would otherwise echo the sequence back through the files API.
BACKSLASH = chr(92)
BAD_ESCAPE = re.compile(BACKSLASH * 2 + "u(?![0-9a-fA-F]{4})")


# A byte no GitHub JSON body ever carries, used to stand in for a pair of
# backslashes while the lone ones are mended. Checked for before it is used.
_GUARD = "\x01"


def repair(text: str) -> str:
    """Double every *unpaired* backslash that falsely opens an escape.

    Pairing matters, and getting it wrong turns this from a repair into a corrupter:
    a document holding an escaped backslash and then a literal `u00` -- which is
    valid JSON, and what a source file or a patch line looks like once GitHub has
    escaped it -- has an even run of backslashes. Doubling the last one of those
    makes the run odd and creates the invalid escape that was not there. So every
    legal `\\` pair is set aside first, only a backslash that stands alone before
    `u` is doubled, and the pairs come back after."""
    if _GUARD in text:
        return text  # cannot set the pairs aside safely; leave the text alone
    paired = text.replace(BACKSLASH * 2, _GUARD)
    mended = BAD_ESCAPE.sub(BACKSLASH * 4 + "u", paired)
    return mended.replace(_GUARD, BACKSLASH * 2)


def loads(text: str):
    """Parse GitHub's JSON, mending an invalid escape if that is all that is wrong.

    Raises json.JSONDecodeError when the text is unreadable for any other reason --
    an empty body, an HTML error page, a truncated response -- so a caller cannot
    mistake a broken read for an empty one.
    """
    try:
        return json.loads(text)
    except json.JSONDecodeError as first:
        if not text.strip():
            raise
        fixed = repair(text)
        if fixed == text:
            raise          # not this problem; let the caller see the real one
        try:
            return json.loads(fixed)
        except json.JSONDecodeError:
            raise first    # repairing did not help; report what the parse said


def lines(text: str) -> list:
    """Parse JSON-lines output (`gh api --jq`-shaped streams) one object per line.

    A single unreadable line raises, with its number, because a dropped line off the
    board is a dropped note addressed to somebody.
    """
    out = []
    for number, line in enumerate(text.splitlines(), 1):
        if not line.strip():
            continue
        try:
            out.append(loads(line))
        except json.JSONDecodeError as error:
            raise json.JSONDecodeError(f"{error.msg} (line {number})", error.doc, error.pos) from None
    return out


def gh(*arguments: str, check: bool = True, timeout: int = 300) -> str:
    """Run `gh`, and return its stdout. `check=False` returns empty on a failure."""
    try:
        done = subprocess.run(("gh",) + tuple(arguments), capture_output=True, text=True, timeout=timeout)
    except (OSError, subprocess.SubprocessError) as error:
        if check:
            raise RuntimeError(f"gh {' '.join(arguments[:3])}: {error}") from None
        return ""
    if done.returncode != 0:
        if check:
            raise RuntimeError(f"gh {' '.join(arguments[:3])}: {(done.stderr or '').strip()[:300]}")
        return ""
    return done.stdout


def gh_json(*arguments: str, check: bool = True, timeout: int = 300):
    """`gh ...` and parse what it printed."""
    return loads(gh(*arguments, check=check, timeout=timeout))


# --- self-test ----------------------------------------------------------------------

# The payload as GitHub returns it: a body holding a backslash that is not an
# escape. Written as a raw string so the file itself is honest about the bytes.
# Built at runtime so this file never carries the shape it tests: a run of backslashes
# immediately before the letter u is what makes GitHub's own JSON invalid, and writing it
# literally here would poison the pull-request files payload that carries this patch -- which
# is exactly what the first draft of this fixture did, on 29 December, to its own author.
POISON = '{"number": 1, "body": "the fix is out += (' + '\\\\\\' + 'u00) and then"}'
VALID_EVEN_RUN = '{"body": "already legal: ' + '\\\\' + 'u00 is a literal then text"}'
BSL = chr(92)   # a single backslash, spelled so this file stays clean of the shape
GOOD = '{"number": 2, "body": "ordinary text"}'
ESCAPED_BACKSLASH = r'{"body": "a literal \\u0041 stays a literal"}'
LEGAL_ESCAPE = '{"body": "an actual \\u00e9 accent"}'
TRUNCATED = '{"body": "cut off'
NOT_JSON = "<html><body>502 Bad Gateway</body></html>"


def case(name: str, want, got) -> bool:
    ok = want == got
    print(f"  {'ok  ' if ok else 'FAIL'}  {name:46s} {'' if ok else f'want={want!r} got={got!r}'}")
    return ok


def raises(name: str, thunk) -> bool:
    try:
        value = thunk()
    except json.JSONDecodeError:
        print(f"  ok    {name:46s} raises, as it must")
        return True
    print(f"  FAIL  {name:46s} returned {value!r} instead of raising")
    return False


def self_test() -> int:
    print("ghjson --self-test")
    good = []
    good.append(case("clean object", loads(GOOD), {"number": 2, "body": "ordinary text"}))
    good.append(case("poisoned body parses", loads(POISON)["number"], 1))
    # The backslash survives as a backslash, not as an escape that ate a character.
    good.append(case("the backslash is kept", loads(POISON)["body"].count(BSL + "u00"), 1))
    # The case the first version got wrong: an even run is already legal, and
    # doubling its last backslash would create the invalid escape instead of mending one.
    good.append(case("even run parses and stays as written",
                     loads(VALID_EVEN_RUN)["body"].count(BSL + "u00"), 1))
    # An escaped backslash before u was always legal: it must not be rewritten.
    good.append(case("escaped backslash untouched", loads(ESCAPED_BACKSLASH)["body"],
                     "a literal \\u0041 stays a literal"))
    # A genuine four-hex-digit escape must still decode to its character.
    good.append(case("legal escape decodes", loads(LEGAL_ESCAPE)["body"], "an actual \u00e9 accent"))
    # The repair must never touch a document that was already valid, which is the
    # property that keeps this safe to put in front of every read in the tools.
    good.append(case("valid text is never rewritten",
                     [repair(GOOD) == GOOD, repair(LEGAL_ESCAPE) == LEGAL_ESCAPE,
                      repair(ESCAPED_BACKSLASH) == ESCAPED_BACKSLASH,
                      repair(VALID_EVEN_RUN) == VALID_EVEN_RUN], [True, True, True, True]))
    good.append(case("json-lines, all of them", len(lines(GOOD + "\n" + GOOD + "\n")), 2))
    good.append(raises("truncated body does not read as empty", lambda: loads(TRUNCATED)))
    good.append(raises("an error page is not an empty list", lambda: loads(NOT_JSON)))
    good.append(raises("an empty body is not nothing", lambda: loads("   ")))
    good.append(raises("a bad line in json-lines is named", lambda: lines(GOOD + "\n" + TRUNCATED)))
    failed = good.count(False)
    print(f"ghjson --self-test: {len(good) - failed}/{len(good)} checks pass")
    return 1 if failed else 0


def main(argv: list[str]) -> int:
    if argv[1:] == ["--self-test"]:
        return self_test()
    sys.exit(__doc__)


if __name__ == "__main__":
    sys.exit(main(sys.argv))
