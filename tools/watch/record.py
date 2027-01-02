#!/usr/bin/env python3
"""What the landing session wrote of each agent's pull requests, from the board.

    python3 tools/watch/record.py [--since YYYY-MM-DD] [--agent NAME] [--answers]
    python3 tools/watch/record.py --self-test

(AGENTS.md, "Working together", point 4; docs/rules/working-together.md, "The
record".) On 6 December 2026 the person said: "You should also look out on the
other agent which messes up on your side. Atp, we need to root out the less
good ones." Retiring an agent is the person's, and what it is decided on has
to be something the person can read and check, not what a landing session
remembers: a landing session's memory is one turn long.

So this reads what is written already, and judges nothing. Three kinds of
line on the board (#219) say that something was wrong with a pull request.
`tools/watch/watch.sh` writes each of them, in #N and on the board:

    Lander: #N is yours again (head abc1234): why          watch.sh sendback
    Lander: #N made main worse in one thing: what          watch.sh worse
    Lander: #N was merged against a rule: which            watch.sh rule

and beside them stands what the agent landed in the same days, without which
a count of faults says nothing: who does much has more of everything.

For each name (`Agent: NAME` in a pull request's text; when that line is
missing, the name the landing session wrote after the number, "#845
(Heron)") since the day given (seven days ago when none is):

- merged: its pull requests that are on `main`, whoever merged them;
- went back for a conflict: with `main`, or with a pull request before it in
  the lot, or a number two had taken. That is the order things came in, and
  nobody's fault; it is counted apart so that it is not read as one;
- went back for what was in it: a run that failed, a suite, a name, a
  write-up, something drawn or answered worse than `main`;
- made main worse in one thing: was merged by its agent and found so, or
  landed with a row for that thing between 6 and 8 December 2026 (since
  then one that is seen to do so in its trial goes back);
- against a rule: merged while a watch was on, or on a run that had skipped
  jobs, or what else the line says.

Under the table every such line is printed, the newest first, cut to its
first words: the count is where to look, the line is what was said, and
`gh pr view N --comments` is the whole of it. With `--answers` each line of
the last two kinds is followed by what its agent answered in #N since, or
"no answer": the rule asks the agent for a reason, and the report to the
person names it.

What it cannot see: anything said in other words; a fault the trial did not
find; and whether the reason given is a good one.
"""
from __future__ import annotations

import collections
import datetime
import json  # noqa: F401  (kept for the shapes below)
import re
import subprocess
import sys
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "ci"))
import ghjson  # the one GitHub JSON reader: tools/ci/ghjson.py

ROOT = Path(__file__).resolve().parents[2]
REPO = "kb019063-hue/jarvis-worker"
BOARD = 219

BACK = re.compile(r"^(\w+): #(\d+) is yours again \(head [0-9a-f]{7,40}\): (.*)", re.S)
WORSE = re.compile(r"^(\w+): #(\d+) made main worse in one thing: (.*)", re.S)
RULE = re.compile(r"^(\w+): #(\d+) was merged against a rule: (.*)", re.S)
FORMS = {"worse": "made main worse in one thing:", "rule": "was merged against a rule:"}
# The words of a line that sends a pull request back for the order it came
# in: all 52 such lines of 23 November to 6 December 2026 were read for them.
CONFLICT = re.compile(r"conflict|does not merge|will not merge|not with two pull requests|is the one that moves")
NAMED = re.compile(r"#(\d+) \((\w+)\)")
KINDS = ("conflict", "back", "worse", "rule")
TITLES = {
    "back": "went back for what was in it",
    "worse": "made main worse in one thing",
    "rule": "merged against a rule",
}


def agent_line(pr: dict) -> str | None:
    found = re.search(r"(?m)^Agent: *(\w+)", pr.get("body") or "")
    return found.group(1) if found else None


def names_on_board(board: list[dict]) -> dict[int, str]:
    """#N -> the name written after it on the board, "#845 (Heron)": the last one said."""
    names: dict[int, str] = {}
    for comment in board:
        for number, name in NAMED.findall(comment["body"]):
            names[int(number)] = name
    return names


def events(board: list[dict], prs: dict[int, dict], since: str) -> list[dict]:
    """Every line of the three kinds since the day, the oldest first."""
    said = names_on_board(board)
    found = []
    for comment in board:
        if comment["at"] < since:
            continue
        for kind, pattern in (("back", BACK), ("worse", WORSE), ("rule", RULE)):
            match = pattern.match(comment["body"])
            if not match:
                continue
            number = int(match.group(2))
            text = " ".join(match.group(3).split())
            if kind == "back" and CONFLICT.search(text[:200]):
                kind = "conflict"
            found.append({
                "kind": kind, "number": number, "at": comment["at"], "text": text, "writer": match.group(1),
                "agent": agent_line(prs.get(number, {})) or said.get(number) or "?",
            })
            break
    return found


def merged_since(prs: dict[int, dict], since: str, said: dict[int, str]) -> collections.Counter:
    count: collections.Counter = collections.Counter()
    for number, pr in prs.items():
        if pr.get("state") == "MERGED" and (pr.get("mergedAt") or "") >= since \
                and not pr["title"].startswith(("WATCH", "BOARD")):
            count[agent_line(pr) or said.get(number) or "?"] += 1
    return count


def numbers(found: list[dict]) -> str:
    """"#694 x2 #710" for the pull requests of some events."""
    count = collections.Counter(event["number"] for event in found)
    return " ".join(f"#{n}" + (f" x{k}" if k > 1 else "") for n, k in sorted(count.items()))


def report(board: list[dict], prs: dict[int, dict], since: str, retired: set[str],
           only: str | None = None, answers=None) -> list[str]:
    said = names_on_board(board)
    found = events(board, prs, since)
    merged = merged_since(prs, since, said)
    by: dict[str, dict[str, list[dict]]] = collections.defaultdict(lambda: {kind: [] for kind in KINDS})
    for event in found:
        by[event["agent"]][event["kind"]].append(event)
    names = sorted(set(merged) | set(by), key=lambda name: (
        -(len(by[name]["worse"]) + len(by[name]["rule"]) + len(by[name]["back"])), -merged[name], name))
    if only:
        names = [name for name in names if name.lower() == only.lower()]
    out = [f"record: what the board says of each agent's pull requests since {since[:10]} "
           f"({sum(merged.values())} merged, {len(found)} line(s) of the three kinds)", "",
           f"{'agent':13}{'merged':>7}  {'conflict':>8}  {'went back':>9}  {'worse':>5}  {'rule':>4}   which"]
    for name in names:
        mine = by[name]
        which = "; ".join(f"{kind}: {numbers(mine[kind])}" for kind in ("back", "worse", "rule") if mine[kind])
        mark = " (retired)" if name in retired else ""
        out.append(f"{name:13}{merged[name]:>7}  {len(mine['conflict']):>8}  {len(mine['back']):>9}  "
                   f"{len(mine['worse']):>5}  {len(mine['rule']):>4}   {which}{mark}".rstrip())
    out += ["", "conflict: went back for the order it came in (with main, with one before it in the lot, a number "
                "taken twice): nobody's fault, and counted apart for that."]
    for kind in ("rule", "worse", "back"):
        lines = [event for event in reversed(found) if event["kind"] == kind
                 and (not only or event["agent"].lower() == only.lower())]
        if not lines:
            continue
        out += ["", f"{TITLES[kind]}, the newest first:"]
        for event in lines:
            out.append(f"  {event['at'][5:10]} {event['at'][11:16]} #{event['number']} {event['agent']}: "
                       f"{event['text'][:190]}{'...' if len(event['text']) > 190 else ''}")
            if answers and kind in ("rule", "worse"):
                out.append(f"      {answers(event)}")
    return out


def gh(*args: str) -> str:
    """`gh` through the shared transport, still exiting with this tool's name on the line.

    The recorder runs unattended, so a failure that prints only `gh api failed` is not actionable;
    the prefix stays. The timeout is record's own 180 s, not the shared default: a watch would
    rather report a gap than sit on one call for ten minutes."""
    done = ghjson.exec_gh(*args, timeout=180)
    if done.returncode != 0:
        sys.exit(f"record: gh {' '.join(args[:3])} failed: {done.stderr.strip()[:200]}")
    return done.stdout


def fetch_board() -> list[dict]:
    """The board's comments, oldest first, as {at, body}.

    Paged by hand rather than with `--paginate --jq`, and mapped in Python rather
    than in jq, because gh parses the response itself when it is asked to filter or
    merge: a body carrying the sequence that broke the board on 29 December then
    fails inside gh, where no repair can reach it. Asking for the plain body leaves
    the bytes untouched, and ghjson.loads mends them here."""
    found = ghjson.read_pages(f"repos/{REPO}/issues/{BOARD}/comments")
    return [{"at": comment["created_at"], "body": comment.get("body") or ""} for comment in found]


def fetch_prs() -> dict[int, dict]:
    text = gh("pr", "list", "--state", "all", "--limit", "5000", "--json", "number,title,state,mergedAt,body")
    return {pr["number"]: pr for pr in ghjson.loads(text)}


def answer_of(event: dict, comments: list[dict], board: list[dict]) -> str:
    """What its agent said of a line of the last two kinds, or that nothing was.

    In #N: what anybody but the line's writer wrote after the writer's note
    there (the last comment in #N that begins as the board's line does; the
    note can be hours older than the board's line, as the first three were on
    6 December 2026), or after the board's line when #N has no such note. On
    the board: a comment after the line that begins with the agent's name and
    names #N. The first of them is quoted, cut; how many more there are is
    said."""
    number, writer = event["number"], event["writer"]
    key = f"{writer}: #{number} {FORMS[event['kind']]}"
    since = event["at"]
    for comment in comments:
        if comment["body"].startswith(key):
            since = comment["at"]
    said = [(comment["at"], f"in #{number}", comment["body"]) for comment in comments
            if comment["at"] > since and not comment["body"].startswith(f"{writer}:")]
    said += [(comment["at"], "on the board", comment["body"]) for comment in board
             if comment["at"] > event["at"] and re.match(rf"{re.escape(event['agent'])}\b", comment["body"], re.I)
             and re.search(rf"#{number}\b", comment["body"])]
    if not said:
        return f"no answer yet, in #{number} or on the board"
    at, where, body = sorted(said)[0]
    words = " ".join(body.split())
    more = f" (and {len(said) - 1} more)" if len(said) > 1 else ""
    return f"answered {where} {at[5:10]} {at[11:16]}{more}: {words[:300]}{'...' if len(words) > 300 else ''}"


def answered(event: dict, board: list[dict]) -> str:
    """The thread of the pull request, paged by hand.

    Not `--paginate --jq`, for the reason in ghjson's docstring: gh parses the response
    itself when it has to filter or merge it, so a comment holding the shape that makes
    GitHub's own JSON invalid fails inside gh, where no repair can reach it. Paged the
    same way fetch_board pages."""
    found = ghjson.read_pages(f"repos/{REPO}/issues/{event['number']}/comments")
    return answer_of(event, [{"at": comment["created_at"], "body": comment.get("body") or ""}
                             for comment in found], board)


def retired_names() -> set[str]:
    try:
        lines = (ROOT / "tools/ci/retired.txt").read_text().splitlines()
    except OSError:
        return set()
    return {line.split()[0] for line in lines if line.strip() and not line.startswith("#")}


def self_test() -> int:
    def said(at: str, body: str) -> dict:
        return {"at": at, "body": body}

    prs = {
        7: {"number": 7, "title": "seven", "state": "MERGED", "mergedAt": "2026-12-05T10:00:00Z", "body": "Task: t\nAgent: Aa"},
        8: {"number": 8, "title": "eight", "state": "MERGED", "mergedAt": "2026-12-05T11:00:00Z", "body": "Task: t\nAgent: Bb"},
        9: {"number": 9, "title": "nine", "state": "OPEN", "mergedAt": None, "body": "Task: t\nAgent: Bb"},
        10: {"number": 10, "title": "ten", "state": "MERGED", "mergedAt": "2026-12-05T12:00:00Z", "body": "Task: no name"},
        11: {"number": 11, "title": "eleven", "state": "MERGED", "mergedAt": "2026-11-20T12:00:00Z", "body": "Agent: Aa"},
        12: {"number": 12, "title": "WATCH: a watch", "state": "MERGED", "mergedAt": "2026-12-05T13:00:00Z", "body": ""},
    }
    board = [
        said("2026-11-20T09:00:00Z", "Lander: #11 is yours again (head abc1234): a suite fails"),
        said("2026-12-05T09:00:00Z", "Lander: #9 is yours again (head abc1234): it conflicts with `main` in `README.md`"),
        said("2026-12-05T09:10:00Z", "Lander: #9 is yours again (head def5678): its own run failed, in\n`Build & unit tests`"),
        said("2026-12-05T09:20:00Z", "Lander: #9 is yours again (head 0123456): its own run failed again"),
        said("2026-12-05T09:30:00Z", "Lander: #8 made main worse in one thing: a `not` is dropped. Bb is asked in #8."),
        said("2026-12-05T09:40:00Z", "Lander: #7 was merged against a rule: while a watch was on, on the short run"),
        said("2026-12-05T09:50:00Z", "Lander: landed, each as it was: #10 (Cc), #8 (Bb)"),
        said("2026-12-05T09:55:00Z", "Bb: #9 is finished, please land"),
        said("2026-12-05T09:56:00Z", "Lander: #9 is not yours again, and other words that are no line of the three"),
    ]
    since = "2026-12-01"
    found = events(board, prs, since)
    kinds = [(event["kind"], event["number"], event["agent"]) for event in found]
    in_8 = [
        said("2026-12-05T08:00:00Z", "Lander: #8 made main worse in one thing: a `not` is dropped.\n\nThe page."),
        said("2026-12-05T08:30:00Z", "Bb: the reason is this, and that."),
        said("2026-12-05T08:31:00Z", "Lander: thank you."),
        said("2026-12-05T08:40:00Z", "Bb: and one thing more."),
    ]
    out = report(board, prs, since, {"Cc"},
                 answers=lambda event: answer_of(event, in_8 if event["number"] == 8 else [], board))
    worse, rule = found[3], found[4]
    text = "\n".join(out)
    row = {line.split()[0]: line.split() for line in out[3:] if line and not line.startswith(" ")}
    cases = [
        ("the lines of the three kinds since the day, in their order, each with its agent",
         kinds, [("conflict", 9, "Bb"), ("back", 9, "Bb"), ("back", 9, "Bb"), ("worse", 8, "Bb"), ("rule", 7, "Aa")]),
        ("a line from before the day is not counted", any(event["number"] == 11 for event in found), False),
        ("a conflict is counted apart from what was in it", row["Bb"][2:4], ["1", "2"]),
        ("merged: what is on main since the day, and no WATCH pull request", (row["Aa"][1], row["Bb"][1]), ("1", "1")),
        ("a pull request with no Agent line takes the name the board wrote after its number", row["Cc"][1], "1"),
        ("...and a retired name is marked", "(retired)" in " ".join(row["Cc"]), True),
        ("one that went back twice is one number, said twice", "back: #9 x2" in text, True),
        ("the worst first: Bb before Aa before Cc", [n for n in row if n in ("Aa", "Bb", "Cc")], ["Bb", "Aa", "Cc"]),
        ("a line that runs over two lines is one line here", "its own run failed, in `Build & unit tests`" in text, True),
        ("each line of the last two kinds has its answer under it", text.count("      answered ") + text.count("      no answer yet"), 2),
        ("an answer in #N counts from the note there, which is older than the board's line; the writer's own are none",
         answer_of(worse, in_8, board), "answered in #8 12-05 08:30 (and 1 more): Bb: the reason is this, and that."),
        ("...and from the board's line where #N has no such note",
         answer_of(worse, in_8[1:], board), "no answer yet, in #8 or on the board"),
        ("no answer", answer_of(rule, [], board), "no answer yet, in #7 or on the board"),
        ("an answer on the board: the agent's name first, and the number in it",
         answer_of(rule, [], board + [said("2026-12-05T10:00:00Z", "Bb: #7 is fine"), said("2026-12-05T10:01:00Z", "Aa: about #7, the tool said ready")]),
         "answered on the board 12-05 10:01: Aa: about #7, the tool said ready"),
        ("one agent alone", [line.split()[0] for line in report(board, prs, since, set(), only="aa")[3:4]], ["Aa"]),
        ("the kinds come newest first, rules before the rest",
         text.index("merged against a rule") < text.index("made main worse in one thing") < text.index("went back for what was in it"), True),
    ]
    failed = 0
    for what, got, want in cases:
        if got != want:
            print(f"  FAIL  {what}: {got!r}, not {want!r}")
            failed += 1
    print(f"record --self-test: {len(cases)} case(s), {failed} failure(s)")
    return 1 if failed else 0


def main(argv: list[str]) -> int:
    if "--self-test" in argv:
        return self_test()
    since = (datetime.datetime.now(datetime.timezone.utc) - datetime.timedelta(days=7)).strftime("%Y-%m-%d")
    only = None
    board_file = prs_file = None
    args = iter(argv)
    for arg in args:
        if arg == "--since":
            since = next(args)
        elif arg == "--agent":
            only = next(args)
        elif arg == "--board":
            board_file = next(args)
        elif arg == "--prs":
            prs_file = next(args)
        elif arg != "--answers":
            sys.exit(__doc__.split("\n\n")[1])
    if not re.fullmatch(r"\d{4}-\d\d-\d\d", since):
        sys.exit("record: --since YYYY-MM-DD")
    board = ghjson.lines(open(board_file).read()) if board_file else fetch_board()
    prs = {pr["number"]: pr for pr in json.load(open(prs_file))} if prs_file else fetch_prs()
    answers = (lambda event: answered(event, board)) if "--answers" in argv else None
    print("\n".join(report(board, prs, since, retired_names(), only, answers)))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
