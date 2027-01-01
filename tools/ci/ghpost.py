#!/usr/bin/env python3
"""The one way an agent posts text to GitHub: it checks what you send and keeps the review state.

    python3 tools/ci/ghpost.py comment N FILE      # a comment on pull request or issue N
    python3 tools/ci/ghpost.py body N FILE         # the body of pull request N
    python3 tools/ci/ghpost.py title N "text"      # the title of pull request N
    python3 tools/ci/ghpost.py edit-comment ID FILE  # replace comment ID (the repair verb)
    python3 tools/ci/ghpost.py ... --mend          # post the mended text instead of refusing
    python3 tools/ci/ghpost.py --self-test         # the rules, on a fake transport; posts nothing

Why a command and not another rule. #1670 taught the fleet's tools to *read* a response GitHub
returns unparseable, and #1695 gave a checker to run before sending the shape that causes it. Both
are correct and both are optional, and optional has not held: the tracked files carrying the shape
went from 41 to 55 in the day after #1695 landed, and the fleet's own instructions that tell an
agent to post with `gh api -X POST` or `gh pr comment` number about sixteen, across
`check_pr.py` and five rule documents. A safety property that lives in prose read under time
pressure is a suggestion. So the advice points here instead, and the safe thing became the easy
thing.

What it refuses. A backslash immediately followed by the letter u, where the next four characters
are not hex digits. On 29 December 2026 that made GitHub hand back unreadable JSON from a
pull-request files payload (a committed test fixture), from a board comment, and from a commit
message — three surfaces, and the second time it was even a run of two backslashes, which the
parity rule I had published said was safe. The rule therefore predicts nothing and flags any such
run; see tools/ci/ghsanity.py and docs/findings/1695-…md.

What it guards, and what it does not claim. This fleet recorded, on 28–30 December, that a body
PATCH through `gh api` left a ready pull request as a draft — the note is in `check_pr.py`'s own
advice and I have been bitten by it twice, discovering both times only because some other check
contradicted the state I believed. On 31 December a controlled test found otherwise: a body PATCH,
a title PATCH, and a PATCH against a draft all left the review state exactly as it was. Either
GitHub changed under us or the earlier observations had another cause, and nothing here can tell
which. So `body` and `title` read the state first and put it back only if it moved: one extra read,
correct under either behaviour, and deliberately not sold as a fix for a bug measured today. The
lesson is the one in docs/findings/1695-…md — a belief about someone else's service, inherited from
notes instead of measured, is not a fact.
"""

from __future__ import annotations

import subprocess
import sys
import tempfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import ghsanity  # the shape and the mender live there: one rule, not two
import ghjson   # the transport: exec_gh is the only place that runs gh

USAGE = __doc__


def gh(*arguments: str, check: bool = True) -> subprocess.CompletedProcess:
    """Run `gh`. Everything this tool sends leaves through here, so the test can watch it.

    It is the shared transport underneath, so the timeout and the single place that knows how `gh`
    is invoked apply to a post as well as to a read."""
    return ghjson.exec_gh(*arguments)


def repo_slug() -> str:
    """`owner/repo` from the checkout's origin remote."""
    done = subprocess.run(("git", "remote", "get-url", "origin"), capture_output=True, text=True)
    if done.returncode != 0:
        sys.exit("ghpost: cannot read the origin remote, so it cannot name the repository")
    url = done.stdout.strip()
    if url.endswith(".git"):
        url = url[:-4]
    if url.startswith("git@"):
        return url.split(":", 1)[1]
    return url.split("/", 3)[3] if "://" in url else url


def payload(text: str) -> str:
    """An `@path` argument for `gh api -F`, holding TEXT.

    A body is long, may hold quotes, backticks and newlines, and starts with a line the claim
    protocol reads. Passing it as a command-line argument is how a body ends up mangled by the
    shell, which is a failure mode the rules already had to write down twice."""
    handle = tempfile.NamedTemporaryFile("w", suffix=".md", delete=False, encoding="utf-8")
    handle.write(text)
    handle.close()
    return "@" + handle.name


def guard(text: str, what: str, mend: bool) -> str:
    """Refuse hazardous TEXT, or return it mended when MEND says so."""
    sites = ghsanity.scan(text)
    if not sites:
        return text
    print(f"ghpost: refusing to post {what}: {len(sites)} hazardous site(s)")
    for site in sites[:8]:
        print(f"  char {site['at']:7d}  {site['backslashes']} backslash(es) ({site['parity']}) "
              f"before u, tail {site['tail']!r}")
        print(f"     ...{site['context']}...")
    if len(sites) > 8:
        print(f"  ... and {len(sites) - 8} more")
    if not mend:
        print("Say it in prose (`backslash-u`), or post the mended text with --mend: it inserts a "
              "zero-width separator that renders identically. Sending it as-is has made GitHub "
              "answer a read of the pull request or board that carried it with JSON no client can "
              "parse, which blinds the landing session rather than this command.")
        raise SystemExit(1)
    print("ghpost: --mend given, posting the mended text (a zero-width separator after the "
          "backslash; it renders the same and the stored bytes differ by that one character).")
    return ghsanity.mend(text)


def review_state(number: int) -> bool:
    """True when pull request N is a draft right now."""
    done = gh("api", f"repos/{repo_slug()}/pulls/{number}", "--jq", ".draft")
    return done.stdout.strip() == "true"


def post_comment(number: int, text: str) -> None:
    done = gh("api", "--method", "POST", f"repos/{repo_slug()}/issues/{number}/comments",
              f"-F", f"body={payload(text)}")
    if done.returncode != 0:
        sys.exit(f"ghpost: the comment was not accepted: {done.stderr.strip()[:200]}")


def edit_comment(comment_id: int, text: str) -> None:
    """Replace a comment already on the board or a pull request.

    This is the verb that clears a poisoned comment, so it checks what it writes: repairing one
    outage by posting the same shape again is not a repair."""
    done = gh("api", "--method", "PATCH", f"repos/{repo_slug()}/issues/comments/{comment_id}",
              "-F", f"body={payload(text)}")
    if done.returncode != 0:
        sys.exit(f"ghpost: the comment edit was not accepted: {done.stderr.strip()[:200]}")


def set_body(number: int, text: str) -> None:
    done = gh("api", "--method", "PATCH", f"repos/{repo_slug()}/pulls/{number}",
              "-F", f"body={payload(text)}")
    if done.returncode != 0:
        sys.exit(f"ghpost: the body was not accepted: {done.stderr.strip()[:200]}")


def set_title(number: int, title: str) -> None:
    done = gh("api", "--method", "PATCH", f"repos/{repo_slug()}/pulls/{number}", "-F", f"title={title}")
    if done.returncode != 0:
        sys.exit(f"ghpost: the title was not accepted: {done.stderr.strip()[:200]}")


def restore_state(number: int, was_draft: bool) -> None:
    """Put the review state back, if the PATCH moved it.

    See the module docstring: the reset is recorded in this fleet's notes but did not
    reproduce on 31 December, so this is a guard that costs one read, not a cure."""
    now_draft = review_state(number)
    if was_draft or not now_draft:
        return                                  # it started as a draft, or nothing changed
    done = gh("pr", "ready", str(number))
    if done.returncode != 0:
        print(f"ghpost: WARNING the pull request is now a DRAFT and could not be readied again: "
              f"{done.stderr.strip()[:160]}\n        run `gh pr ready {number}` before the "
              "landing session looks, or it will not be taken.")
        return
    print(f"ghpost: GitHub had made pull request {number} a draft again, and it is ready once more.")


def self_test() -> int:
    """The rules above, against a transport that posts nothing."""
    print("ghpost --self-test")
    calls: list[tuple[str, ...]] = []
    state = {"draft": False}

    def fake(*arguments: str, check: bool = True) -> subprocess.CompletedProcess:
        calls.append(arguments)
        joined = " ".join(arguments)
        if "--jq" in joined and ".draft" in joined:
            return subprocess.CompletedProcess(arguments, 0, "true" if state["draft"] else "false", "")
        return subprocess.CompletedProcess(arguments, 0, "{}", "")

    real_gh, real_slug = sys.modules[__name__].gh, sys.modules[__name__].repo_slug
    sys.modules[__name__].gh, sys.modules[__name__].repo_slug = fake, lambda: "o/r"
    B = chr(92)
    good = []
    try:
        # 1. a hazardous body is refused, and nothing is sent at all.
        calls.clear()
        try:
            guard("a body with " + B * 2 + "u00 in it", "a body", mend=False)
            good.append(False)
        except SystemExit:
            good.append(not calls)
        print(f"  {'ok  ' if good[-1] else 'FAIL'}  {'hazardous text is refused before anything is sent':52s}")

        # 2. --mend returns the mended text and says so.
        mended = guard("a body with " + B * 7 + "u00 in it", "a body", mend=True)
        good.append(len(ghsanity.scan(mended)) == 0 and mended.replace("\u200b", "").count(B * 7) == 1)
        print(f"  {'ok  ' if good[-1] else 'FAIL'}  {'--mend returns clean text and keeps the visible one':52s}")

        # 3. ordinary text passes straight through, unchanged.
        plain = "Task: a row\nFiles: `src/a.cpp`\nPhase and finding: 1717\n"
        good.append(guard(plain, "a body", mend=False) == plain)
        print(f"  {'ok  ' if good[-1] else 'FAIL'}  {'clean text is returned untouched':52s}")

        # 4. a ready pull request is made ready again if the PATCH left it a draft.
        calls.clear(); state["draft"] = False
        before = review_state(1717)
        set_body(1717, plain); state["draft"] = True          # GitHub's own doing
        restore_state(1717, was_draft=before)
        good.append(before is False and ("pr", "ready", "1717") in calls)
        print(f"  {'ok  ' if good[-1] else 'FAIL'}  {'a ready pull request is made ready after a body edit':52s}")

        # 5. one that started as a draft stays a draft.
        calls.clear(); state["draft"] = True
        before = review_state(1717)
        set_title(1717, "WIP: a change"); state["draft"] = True
        restore_state(1717, was_draft=before)
        good.append(before is True and ("pr", "ready", "1717") not in calls)
        print(f"  {'ok  ' if good[-1] else 'FAIL'}  {'a draft is left a draft':52s}")

        # 6. editing a comment sends the new text, and refuses a hazardous one.
        calls.clear(); state["draft"] = False
        try:
            edit_comment(99, guard("text with " + B + "uZZ here", "a comment", mend=True))
            sent = [a for a in calls if "PATCH" in a and "comments/99" in " ".join(a)]
            good.append(bool(sent))
        except SystemExit:
            good.append(False)
        print(f"  {'ok  ' if good[-1] else 'FAIL'}  {'editing a comment posts the checked text':52s}")

        # 7. the payload is a file reference, never an inline argument.
        calls.clear(); state["draft"] = False
        post_comment(1717, plain)
        sent = [a for a in calls if "POST" in a][0]
        body_arg = next(a for a in sent if a.startswith("body="))
        good.append(body_arg.startswith("body=@") and Path(body_arg[6:]).read_text() == plain)
        print(f"  {'ok  ' if good[-1] else 'FAIL'}  {'a body is sent as a file, byte for byte':52s}")

        # 8. every path carries the repos/ prefix. A fake transport accepts anything, so a
        # missing prefix reads as fine here and returns HTTP 404 against GitHub, which is
        # exactly how this was found: by posting once for real.
        calls.clear(); state["draft"] = False
        post_comment(7, plain); set_body(7, plain); set_title(7, "t"); edit_comment(9, plain)
        paths = [arg for a in calls if a and a[0] == "api" for arg in a
                 if "/" in arg and "=" not in arg and not arg.startswith("-")]
        good.append(bool(paths) and all(p.startswith("repos/o/r/") for p in paths))
        print(f"  {'ok  ' if good[-1] else 'FAIL'}  {'every API path is prefixed for gh':52s}"
              f"{'' if good[-1] else '  ' + repr(paths[:3])}")
    finally:
        sys.modules[__name__].gh, sys.modules[__name__].repo_slug = real_gh, real_slug
    failed = good.count(False)
    print(f"ghpost --self-test: {len(good) - failed}/{len(good)} checks pass")
    return 1 if failed else 0


def main(argv: list[str]) -> int:
    arguments = argv[1:]
    if arguments == ["--self-test"]:
        return self_test()
    mend = "--mend" in arguments
    if mend:
        arguments = [a for a in arguments if a != "--mend"]
    if len(arguments) == 3 and arguments[0] == "edit-comment":
        if not arguments[1].isdigit():
            sys.exit(f"ghpost: {arguments[1]!r} is not a comment id")
        text = (sys.stdin.read() if arguments[2] == "-"
                else (Path(arguments[2]).read_text(encoding="utf-8")
                      if Path(arguments[2]).exists() else arguments[2]))
        edit_comment(int(arguments[1]), guard(text, "a comment", mend))
        print(f"ghpost: edited comment {arguments[1]}")
        return 0
    if len(arguments) == 3 and arguments[0] in {"comment", "body"}:
        kind, raw_number, source = arguments
        if not raw_number.isdigit():
            sys.exit(f"ghpost: {raw_number!r} is not a pull request number")
        number = int(raw_number)
        text = (sys.stdin.read() if source == "-"
                else (Path(source).read_text(encoding="utf-8") if Path(source).exists() else source))
        if kind == "comment":
            post_comment(number, guard(text, "a comment", mend))
            print(f"ghpost: commented on #{number}")
            return 0
        was_draft = review_state(number)
        set_body(number, guard(text, "a pull-request body", mend))
        restore_state(number, was_draft)
        print(f"ghpost: set the body of #{number}")
        return 0
    if len(arguments) == 3 and arguments[0] == "title":
        number = int(arguments[1])
        was_draft = review_state(number)
        set_title(number, guard(arguments[2], "a title", mend))
        restore_state(number, was_draft)
        print(f"ghpost: set the title of #{number}")
        return 0
    print(USAGE, file=sys.stderr)
    return 2


if __name__ == "__main__":
    sys.exit(main(sys.argv))
