#!/usr/bin/env python3
"""The gate: the one commit status without which GitHub merges nothing into `main`.

    python3 tools/ci/gate.py run                    what .github/workflows/landing.yml runs
    python3 tools/ci/gate.py ask NAME N:SHA [...]   what `run` would answer to that request now; posts nothing
    python3 tools/ci/gate.py --self-test            the verdict on made-up requests; needs no network

Why it is here. Since 10 December 2026 nobody merges their own pull request:
everything lands through a watch (AGENTS.md, "Working together"; #1009, on
`main` at 00:51 UTC). `tools/ci/check_pr.py merge N` says so, and in the first
twenty minutes two pull requests were merged by their agent all the same
(#1004 at 00:31 under Lander's watch, #1014 at 01:10 under Junco's, 44 seconds
after it was made ready), each under a lot whose run was going: the lot is
built again on the `main` that moved, a quarter of an hour of everybody's
wait. Nothing in the repository can stop `gh pr merge`; a rule of GitHub's on
`main` can (tools/watch/rule.py), and the one the person set on 28 November
asks for two checks that every pushed head gets by itself.

The gate is a third thing that rule asks for, since the person added it on
10 December 2026 at 03:20 UTC: the commit status `Lands through a watch` on
the head commit. No run of a pull request gives it. It is posted here, by the
workflow `landing.yml` as it is on `main`, when a landing session's tool asks
for it right before it merges that head (`tools/watch/watch.sh land`, `once`,
and `gate W` for the watch's own pull request). Without it GitHub refuses the
merge. Seen fifteen minutes later on #1026, both checks passed and no such
status: `gh pr merge` printed "Pull request #1026 is not mergeable: the base
branch policy prohibits the merge" (and offered `--auto` and `--admin`, which
no session takes), and GitHub's own answer to the merge was "Repository rule
violations found. Required status check "Lands through a watch" is expected."

How a head gets it. No session can post a status: every session is the
person's login with one token, and GitHub answers that token "Resource not
accessible by integration" (tried on 10 December 2026: a status, a check run,
a deployment and `workflow_dispatch` are all refused). What the token can do
is send the repository an event (`repository_dispatch`, type `landing`, with
the session's name and the heads as `N:SHA`); the workflow that event starts
runs with GitHub's own token for the run, which may post statuses, and it
runs the file of `main`, never a pull request's. This file is what it runs:

- the name is a landing session's (Junco, Chukar: docs/rules/landing.md);
- the last status on the board is that session's `WATCH ON` (a watch that is
  past its hour or has not looked for a while is still that session's:
  nobody else has begun one);
- each pull request is open, into `main`, no draft, not under `WIP:`, not
  the board, and its head is the commit the request names (one that was
  pushed to since is read again first);
- it is not the asking session's own, unless it is its watch's own
  (`WATCH:`): a landing session's pull request is landed by the other one.

All of them or none: a lot of which one head is refused gets no status.

What it is not. It is no identity. Any session could send the same event
under a landing session's name, as any session could write `Junco: WATCH ON`
on the board. What it changes is what a merge takes: `gh pr merge` was one
command an agent ran from habit, with the tool's "do not merge" three lines
above it; now GitHub refuses that command, and to get round it an agent has
to pass itself off as a landing session, in writing, where the next watch
reads it (`tools/watch/watch.sh between` names every merge that no lot made).

Nothing here fails a run. The event's run belongs to the commit that is
`main`'s head at that moment, and a failed job there reads as a broken
`main` to everything that counts check runs (`watch.sh` `whole`, `check_pr.py
check_runs`). A refusal is an annotation (`::error::`) of a job that passed;
`watch.sh` finds the run by its title and prints them.

A pull request that changes this file, the workflow or check_pr.py (whose
reading of the board this uses) starts the workflow too, as its own version:
the self-test, one reading of the real board, and one status posted on its
own head under another name (`The gate, tried`), so that what will run on
`main` has run once before it is there. That run does fail when something
does.
"""

from __future__ import annotations

import json
import os
import re
import subprocess
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import ghjson  # the one GitHub JSON reader: tools/ci/ghjson.py
import check_pr  # noqa: E402  (the board, and what a status line is: one definition)

CONTEXT = check_pr.GATE                 # "Lands through a watch", the name the rule on `main` asks for; watch.sh and rule.py have it too
TRIED = "The gate, tried"               # what a pull request that changes the gate posts on its own head
EVENT = "landing"                       # the `repository_dispatch` type .github/workflows/landing.yml listens for
LANDING = ("Junco", "Chukar")  # docs/rules/landing.md; Junco (since 8 December 2026) is the senior landing session since 29 December 2026, on the person's word: the first landing session is no longer a landing session and Virel stepped down from landing that day; Chukar is the second lander under Junco's supervision, on the person's word of 29 December 2026, the name verified before use
HEAD_RE = re.compile(r"(\d+):([0-9a-f]{40})")
FIELDS = "number,title,body,state,isDraft,headRefOid,baseRefName"


def repo() -> str:
    """`repos/OWNER/NAME` on a runner; elsewhere `gh api` fills the two in from the clone."""
    named = os.environ.get("GITHUB_REPOSITORY", "")
    return f"repos/{named}" if named else check_pr.REPO


def parse(heads: str) -> list[tuple[int, str]] | None:
    """`"1005:<40 hex> 993:<40 hex>"` as pairs; None when a word is anything else, or there is none."""
    pairs = []
    for word in heads.split():
        match = HEAD_RE.fullmatch(word)
        if not match:
            return None
        pairs.append((int(match.group(1)), match.group(2)))
    return pairs or None


def agent_of(body: str) -> str:
    for line in (body or "").replace("\r\n", "\n").split("\n"):
        match = check_pr.AGENT_RE.match(line.strip())
        if match:
            return match.group(1)
    return ""


def judge(name: str, pairs: list[tuple[int, str]] | None, watch, prs: dict[int, dict]) -> list[str]:
    """Why the gate stays shut for this request, one line each; none: it opens for every head."""
    sessions = (", ".join(LANDING[:-1]) + " and " + LANDING[-1]) if len(LANDING) > 2 else " and ".join(LANDING)
    if name not in LANDING:
        return [f"`{name or '(no name)'}` is no landing session (they are {sessions}: docs/rules/landing.md). "
                "Nobody merges their own pull request: the next watch takes it as it is"]
    if not pairs:
        return ["the request names no head: `heads` is `N:SHA` for each pull request, the whole forty characters, "
                "with a space between"]
    refused = []
    if watch is None:
        refused.append("the board could not be read, so it cannot be seen whose watch is on: ask again")
    elif not (watch.name == name and watch.state in ("on", "over", "quiet")):
        whose = f" ({watch.name}'s)" if watch.state in ("on", "over", "quiet") and watch.name else ""
        refused.append(f"the last status on the board is not `{name}: WATCH ON`: {watch.says()}{whose}. "
                       f"A head is landed by the session whose watch holds `main` (`tools/watch/watch.sh start`)")
    for number, sha in pairs:
        pr = prs.get(number)
        if not pr:
            refused.append(f"#{number} could not be read as a pull request")
            continue
        title, head = pr.get("title") or "", pr.get("headRefOid") or ""
        own_watch = title.startswith("WATCH:")
        agent = agent_of(pr.get("body") or "")
        if (pr.get("state") or "").upper() != "OPEN":
            refused.append(f"#{number} is not open ({(pr.get('state') or 'unknown').lower()})")
        elif check_pr.NEVER_MERGED_RE.match(title):
            refused.append(f"#{number} is the board, which is never merged")
        elif (pr.get("baseRefName") or "main") != "main":
            refused.append(f"#{number} is not into `main` (into `{pr.get('baseRefName')}`)")
        elif pr.get("isDraft"):
            refused.append(f"#{number} is a draft")
        elif title.startswith("WIP"):
            refused.append(f"#{number} is under `WIP:`")
        elif head != sha:
            refused.append(f"#{number} is at {head[:7]} now and the request names {sha[:7]}: it was pushed to since. "
                           "The watch reads the new head first")
        elif own_watch and agent != name:
            refused.append(f"#{number} is the own pull request of {agent or 'another'}'s watch, not of {name}'s")
        elif agent == name and not own_watch:
            refused.append(f"#{number} is {name}'s own pull request and not its watch's (`WATCH:`): a landing session's "
                           "pull request is landed by the other one (docs/rules/landing.md)")
    return refused


def description(name: str, number: int, sha: str, when: str) -> str:
    """What the status says on the head, in GitHub's 140 characters."""
    return f"{name}'s watch lands #{number} at {sha[:7]} now ({when} UTC). Nobody else merges it."[:140]


def gh(*arguments: str) -> tuple[int, str]:
    """`gh` through the shared transport, kept as `(code, out)`.

    The code is the answer here, not an exception: read_watch has to tell "the board is empty" apart
    from "the board could not be read", and a transport that raises would collapse both into the
    second. 60 s rather than the shared default, because this runs inside a lander's loop and would
    rather move on than wait on one slow call."""
    try:
        result = ghjson.exec_gh(*arguments, timeout=60)
    except RuntimeError as error:          # gh itself could not run, or never answered
        return 1, str(error)
    return result.returncode, (result.stdout if result.returncode == 0 else result.stderr or result.stdout).strip()


def read_watch():
    """The watch the board shows now; None when the board cannot be read."""
    code, listed = gh("pr", "list", "--state", "open", "--limit", "400", "--json", "number,title")
    try:
        board = check_pr.board_number(ghjson.loads(listed)) if code == 0 else None
    except (ValueError, KeyError, TypeError):
        board = None
    comments = check_pr.board_comments(board, back_to=None)
    return None if comments is None else check_pr.watch_state(comments, check_pr.now_utc())


def read_prs(pairs: list[tuple[int, str]] | None) -> dict[int, dict]:
    prs = {}
    for number, _ in pairs or []:
        code, answer = gh("pr", "view", str(number), "--json", FIELDS)
        try:
            prs[number] = ghjson.loads(answer) if code == 0 else None
        except ValueError:
            prs[number] = None
    return prs


def post(sha: str, context: str, text: str) -> str:
    """Post `success` under `context` on a commit; what went wrong, or ""."""
    run = os.environ.get("GITHUB_RUN_ID", "")
    link = f"{os.environ.get('GITHUB_SERVER_URL', 'https://github.com')}/{os.environ.get('GITHUB_REPOSITORY', '')}/actions/runs/{run}"
    code, answer = gh("api", "-X", "POST", f"{repo()}/statuses/{sha}", "-f", "state=success", "-f", f"context={context}",
                      "-f", f"description={text[:140]}", *(("-f", f"target_url={link}") if run else ()), "--jq", ".state")
    return "" if code == 0 and answer == "success" else f"GitHub did not take the status on {sha[:7]}: {answer[:200]}"


def decide(name: str, heads: str) -> tuple[list[tuple[int, str]], list[str]]:
    """(the heads the gate opens for, why it stays shut): one of the two is empty."""
    pairs = parse(heads)
    refused = judge(name, pairs, read_watch() if name in LANDING and pairs else None, read_prs(pairs))
    return ([] if refused else pairs or []), refused


def run() -> int:
    """The workflow's one step. 0 always for the event (see above); the trial of a pull request says 1 when it fails."""
    if os.environ.get("GITHUB_EVENT_NAME") == "pull_request":
        return tried()
    try:
        payload = ghjson.loads(os.environ.get("PAYLOAD") or "{}")
        payload = payload if isinstance(payload, dict) else {}
        name, heads = str(payload.get("name") or ""), str(payload.get("heads") or "")
        opened, refused = decide(name, heads)
        when = f"{check_pr.now_utc():%H:%M:%S}"
        failed = [] if refused else [wrong for wrong in (post(sha, CONTEXT, description(name, number, sha, when))
                                                         for number, sha in opened) if wrong]
        for line in refused + failed:
            print(f"::error title=The gate stays shut::{line}")
        if not refused and not failed:
            print(f"::notice title=The gate is open::{name}: " + ", ".join(f"#{number} at {sha[:7]}" for number, sha in opened))
    except Exception as error:  # noqa: BLE001  (nothing here may fail a job on `main`'s head)
        print(f"::error title=The gate stays shut::tools/ci/gate.py failed: {type(error).__name__}: {error}")
    return 0


def tried() -> int:
    """A pull request that changes the gate: what `main` will run, run once on its own head."""
    bad = self_test(quiet=True)
    print(f"self-test: {'passed' if not bad else f'{bad} FAILED'}")
    watch = read_watch()
    print("the board: " + ("COULD NOT BE READ" if watch is None else f"{watch.says()}{f' ({watch.name})' if watch.name else ''}"))
    head = os.environ.get("GATE_HEAD", "")
    wrong = post(head, TRIED, "The gate's workflow of this head ran: its token posts a status.") if HEAD_RE.fullmatch(f"0:{head}") \
        else "no head to post on (GATE_HEAD)"
    print(f"a status on {head[:7]}: {wrong or 'posted'}")
    return 1 if bad or watch is None or wrong else 0


def ask(name: str, words: list[str]) -> int:
    opened, refused = decide(name, " ".join(words))
    for line in refused:
        print(f"shut: {line}")
    if opened:
        print(f"would open for {name}: " + ", ".join(f"#{number} at {sha[:7]}" for number, sha in opened))
    return 1 if refused else 0


def self_test(quiet: bool = False) -> int:
    from datetime import datetime, timezone
    a, b, c = "a" * 40, "b" * 40, "c" * 40
    hour = datetime(2026, 12, 10, 2, 5, tzinfo=timezone.utc)

    def watch(state: str, name: str):
        return check_pr.Watch(state, name, hour if state != "off" else None, hour if state != "off" else None, None)

    def pr(head: str = a, title: str = "A row", agent: str = "Puffin", **more) -> dict:
        return dict({"title": title, "body": f"Task: a row\nFiles: `src/a.cpp`\nAgent: {agent}\n", "state": "OPEN",
                     "isDraft": False, "headRefOid": head, "baseRefName": "main"}, **more)

    def shut(name: str, pairs, the_watch, prs) -> str:
        return " | ".join(judge(name, pairs, the_watch, prs))[:60]

    lot = [(7, a), (8, b)]
    two = {7: pr(), 8: pr(b, agent="Tamarix")}
    cases = [
        ("a lot of two under the asking session's watch: open", judge("Junco", lot, watch("on", "Junco"), two), []),
        ("...and under Junco's, asked by Junco", judge("Junco", lot, watch("on", "Junco"), two), []),
        ("a watch past its hour, or one that has not looked for a while, is still that session's",
         [judge("Junco", lot, watch(state, "Junco"), two) for state in ("over", "quiet")], [[], []]),
        ("an agent's name: shut, and it is told who lands",
         shut("Puffin", lot, watch("on", "Junco"), two), "`Puffin` is no landing session (they are Junco and Chukar: d"),
        ("no name: the same", shut("", lot, watch("on", "Junco"), two)[:33], "`(no name)` is no landing session"),
        ("no watch on: shut", shut("Junco", lot, watch("off", "Junco"), two)[:58], "the last status on the board is not `Junco: WATCH ON`: no "),
        ("no status at all on the board: shut",
         shut("Junco", lot, check_pr.Watch("none", "", None, None, None), two)[36:], "`Junco: WATCH ON`: no wa"),
        ("the other session's watch is on: shut, and whose it is",
         "(Chukar's)" in " ".join(judge("Junco", lot, watch("on", "Chukar"), two)), True),
        ("the board could not be read: shut", shut("Junco", lot, None, two)[:31], "the board could not be read, so"),
        ("a head that was pushed to since: shut, with both commits",
         shut("Junco", [(7, c)], watch("on", "Junco"), two)[:57], "#7 is at aaaaaaa now and the request names ccccccc: it wa"[:57]),
        ("one of a lot refused: nothing opens (the caller posts only when nothing is refused)",
         len(judge("Junco", [(7, a), (8, c)], watch("on", "Junco"), two)), 1),
        ("a draft, `WIP:`, a merged one, a closed one, the board, one into another branch, one that cannot be read",
         [shut("Junco", [(7, a)], watch("on", "Junco"), {7: that})[:26] for that in (
             pr(isDraft=True), pr(title="WIP: a row"), pr(state="MERGED"), pr(state="CLOSED"), pr(title="BOARD: who has what"),
             pr(baseRefName="other"), None)],
         ["#7 is a draft", "#7 is under `WIP:`", "#7 is not open (merged)", "#7 is not open (closed)",
          "#7 is the board, which is ", "#7 is not into `main` (int", "#7 could not be read as a "]),
        ("a landing session's own pull request is the other's to land",
         [shut("Junco", [(7, a)], watch("on", "Junco"), {7: pr(agent="Junco")})[:34],
          judge("Junco", [(7, a)], watch("on", "Junco"), {7: pr(agent="Tamarix")})],
         ["#7 is Junco's own pull request and", []]),
        ("...but its watch's own is its own to merge, and not the other's",
         [judge("Junco", [(7, a)], watch("on", "Junco"), {7: pr(title="WATCH: 10 December", agent="Junco")}),
          shut("Junco", [(7, a)], watch("on", "Junco"), {7: pr(title="WATCH: 10 December", agent="Chukar")})[:44]],
         [[], "#7 is the own pull request of Chukar's watch"]),
        ("the heads as they are sent: whole commits only",
         [parse(f"7:{a} 8:{b}"), parse(f"7:{a[:7]}"), parse(""), parse(f"7:{a} x"), parse(f"#7:{a}")],
         [lot, None, None, None, None]),
        ("no heads: shut, and how they are written", shut("Junco", None, watch("on", "Junco"), {})[:27], "the request names no head: "),
        ("the agent's name as the body gives it", [agent_of("Task: x\nAgent: Lander\n"), agent_of("Agent: Junco, since 8 December"),
                                                    agent_of("no such line")], ["Lander", "Junco", ""]),
        ("what the status says fits GitHub's 140 characters",
         [len(description("Lander", 100005, a, "02:31:07")) <= 140, description("Junco", 993, a, "02:31:07")],
         [True, "Junco's watch lands #993 at aaaaaaa now (02:31:07 UTC). Nobody else merges it."]),
    ]
    bad = 0
    for label, got, want in cases:
        ok = got == want
        bad += not ok
        if not quiet or not ok:
            print(f"{'ok  ' if ok else 'FAIL'} {label}" + ("" if ok else f"\n       got  {got!r}\n       want {want!r}"))
    if not quiet:
        print(f"{len(cases) - bad} of {len(cases)} passed")
    return bad


def main(arguments: list[str]) -> int:
    if arguments == ["--self-test"]:
        return 1 if self_test() else 0
    if arguments == ["run"]:
        return run()
    if len(arguments) >= 3 and arguments[0] == "ask":
        return ask(arguments[1], arguments[2:])
    print(__doc__.split("\n\n")[1], file=sys.stderr)
    return 2


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
