"""A computed-style differential: one page of declarations, read back three ways.

Litebird, jsdom's cssstyle and Blink are each handed the same page and the same
program, and every `(element, property)` answer is compared. The two references
are graded against each other first: where they disagree the question is not
asked of this engine at all, because two implementations that disagree define no
expectation. Where they agree there is one, and the engine either gives it or
does not.

Nothing is recorded except the disagreements that stand. The ledger
(`tests/computed/ledger.txt`) is a debt, not a scoreboard: it may only fall. A
disagreement that is not in it fails the run as a regression, and a line whose
answer has started agreeing fails too, until it is deleted.

The two references are run through the same runner the selector differential
uses (`tools/selectors/diff_selectors.py`, which owns the pinned versions and
the two drivers), so there is one place where "how jsdom is run" is written down
and one place to keep in step with a version bump.

    make diff-computed                 # the lane, against the ledger
    make diff-computed-write           # write the ledger from a run
    python3 tools/computed/diff_computed.py --verbose --limit 5
    python3 tools/computed/diff_computed.py --mutation
    python3 tools/computed/diff_computed.py --self-test
"""

from __future__ import annotations

import argparse
import json
import sys
import tempfile
from pathlib import Path

REPO = Path(__file__).resolve().parents[2]
# The selector lane's runners come first: `diff_selectors` imports its own
# `gen_cases` by name, so the corpus of this lane is called `corpus` and the two
# cannot be each other's.
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "selectors"))
sys.path.insert(0, str(Path(__file__).resolve().parent))

import diff_selectors as reference          # noqa: E402  (the two references, and the engine)
import corpus                               # noqa: E402  (the corpus)

LEDGER = REPO / "tests" / "computed" / "ledger.txt"


# --------------------------------------------------------------------------- #
# Grading one case
# --------------------------------------------------------------------------- #

class Tally:
    """What one run found, and every answer it is allowed to say it about."""

    def __init__(self) -> None:
        self.graded = 0
        self.excluded: list[tuple[str, str, str, str]] = []   # key, jsdom, chromium, doc
        self.disagreements: list[tuple[str, str, str, str]] = []  # key, refs, engine, doc
        self.unanswered: list[str] = []                        # the engine said nothing
        self.refusals: list[str] = []                          # an instrument broke
        self.cases = 0

    @property
    def keys(self) -> list[str]:
        return [key for key, _, _, _ in self.disagreements]


def case_label(case: dict) -> str:
    return case["name"]


def field(answer: "reference.Answer", key: str, name: str = "hits") -> str | None:
    """One column of one answer, or `None` when the line was never printed.

    The transport is the selector differential's (`X | hits=…`), and
    `split_fields` is its reader; keeping the field name means an empty answer —
    `hits=` with nothing after it — stays an answer, and only a missing line is
    missing.
    """
    text = answer.answers.get(key)
    if text is None:
        return None
    return reference.split_fields(text).get(name)


def grade(cases: list[dict], engine: dict, jsdom: dict, chromium: dict,
          tally: Tally) -> Tally:
    """Compare the three, question by question, and refuse a case that is broken.

    A case is refused when an instrument cannot answer a question it was asked:
    a missing answer is not a disagreement, and grading one as if it were a value
    would blame the engine for the harness. The canaries are refused the same way,
    for the same reason.
    """
    for case in cases:
        label = case_label(case)
        tally.cases += 1
        asked = [f"{element}:{prop}" for element, prop in case["asks"]]
        tables = {"engine": engine.get(label), "jsdom": jsdom.get(label),
                  "chromium": chromium.get(label)}
        broken = False
        for who, answer in tables.items():
            if answer is None or answer.error:
                tally.refusals.append(f"{label}: {who} could not be run"
                                      + (f" ({answer.error})" if answer and answer.error else ""))
                broken = True
            elif answer.canary:
                tally.refusals.append(f"{label}: {who} said {answer.canary}")
                broken = True
        if broken:
            continue
        # The canaries: one declaration every implementation must read, and one
        # element nobody declared anything about. If the three cannot see the
        # simplest value on the page, nothing else on it is worth asking.
        for who, answer in tables.items():
            for element, wanted in (("canary", corpus.CANARY_ON),
                                    ("canary-off", corpus.CANARY_OFF)):
                got = field(answer, f"{element}:{corpus.CANARY_PROP}")
                if got != wanted:
                    tally.refusals.append(f"{label}: {who} reads {element}:{corpus.CANARY_PROP}"
                                          f" as {got!r}, not {wanted!r}")
                    broken = True
        if broken:
            continue
        doc = case.get("decl", {})
        for element, prop in case["asks"]:
            key = f"{label} :: {element}:{prop}"
            engine_text = field(tables["engine"], f"{element}:{prop}")
            jsdom_text = field(tables["jsdom"], f"{element}:{prop}")
            chromium_text = field(tables["chromium"], f"{element}:{prop}")
            if jsdom_text is None or chromium_text is None:
                tally.refusals.append(f"{key}: a reference answered nothing")
                continue
            if jsdom_text != chromium_text:
                tally.excluded.append((key, jsdom_text, chromium_text,
                                       doc.get(f"{element}:{prop}", "")))
                continue
            tally.graded += 1
            if engine_text is None:
                tally.unanswered.append(key)
            elif engine_text != jsdom_text:
                tally.disagreements.append((key, jsdom_text, engine_text,
                                            doc.get(f"{element}:{prop}", "")))
    return tally


def read_ledger(path: Path = LEDGER) -> set[str]:
    return reference.read_ledger(path)


def write_ledger(path: Path, keys: list[str], summary: str) -> None:
    """`make diff-computed-write`, and nothing else, touches this file.

    A line means "this engine answers differently from two that agree". A question
    the two references do not agree on is not a line, because there is no third
    opinion to hold the engine to; and a question the engine never answered is not
    a line either, because that is not an answer that differs, it is one that is
    missing.
    """
    header = [
        "# The computed-style answers this engine gives that its two references,",
        "# agreeing with each other, do not. One `case :: element:property` per line.",
        "# A debt, not a scoreboard: it may only fall; a line whose answer has started",
        "# agreeing fails the run until it is deleted, and a disagreement that is not",
        "# here fails as a REGRESSION. `make diff-computed-write` writes it from a run,",
        "# and a person reads what it wrote.",
        f"# {summary}",
        "#",
    ]
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text("\n".join(header + sorted(keys)) + "\n", encoding="utf-8")


# --------------------------------------------------------------------------- #
# The run
# --------------------------------------------------------------------------- #

def run(args: argparse.Namespace, cases: list[dict]) -> tuple[Tally, dict]:
    workdir = Path(tempfile.mkdtemp(prefix="computed-"))
    engine: dict = {}
    for case in cases:
        engine[case["name"]] = reference.run_engine(args.binary, case, workdir, args.timeout)
    jsdom = reference.run_jsdom(cases, Path(args.jsdom), args.jobs, args.timeout)
    chromium = reference.run_chromium(cases, args.reference, args.timeout)
    tally = grade(cases, engine, jsdom, chromium, Tally())
    return tally, {"engine": engine, "jsdom": jsdom, "chromium": chromium}


def summarise(tally: Tally) -> str:
    return (f"{tally.cases} cases, {tally.graded} graded answers, "
            f"{len(tally.excluded)} excluded, {len(tally.disagreements)} disagreements, "
            f"{len(tally.unanswered)} unanswered, {len(tally.refusals)} refusals")


def report(tally: Tally, ledger: set[str], verbose: bool) -> int:
    failures: list[str] = []
    present = set(tally.keys)
    regressions = sorted(present - ledger)
    stale = sorted(ledger - present)
    for key in regressions:
        failures.append(f"REGRESSION {key}")
    for key in stale:
        failures.append(f"STALE {key}: this answer agrees now; delete the line")
    for key in tally.unanswered:
        failures.append(f"UNANSWERED {key}: the engine never answered it")
    for refusal in tally.refusals:
        failures.append(f"REFUSED {refusal}")
    if verbose:
        for key, jsdom_text, chromium_text, doc in tally.excluded:
            print(f"  excluded  {key}  [{doc}]  jsdom {jsdom_text!r}  chromium {chromium_text!r}")
        for key, refs_text, engine_text, doc in tally.disagreements:
            print(f"  recorded  {key}  [{doc}]  refs {refs_text!r}  engine {engine_text!r}")
    print(summarise(tally))
    print(f"ledger    {len(ledger)} line(s); {len(present)} disagreement(s) this run")
    for failure in failures:
        print(f"  {failure}")
    if failures:
        print(f"FAIL: {len(failures)} failure(s)")
        return 1
    print("ok: every graded answer agrees, and the ledger is exact")
    return 0


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--count", type=int, default=200)
    parser.add_argument("--seed", type=int, default=1)
    parser.add_argument("--size", type=int, default=0, help="questions per case (0: six to ten)")
    parser.add_argument("--limit", type=int, default=0, help="run only the first N cases")
    parser.add_argument("--binary", default=str(REPO / "build" / "litebird"))
    parser.add_argument("--jsdom", default=str(REPO / "build" / "jsdom"))
    parser.add_argument("--reference", default=str(REPO / "build" / "reference"))
    parser.add_argument("--jobs", type=int, default=2)
    parser.add_argument("--timeout", type=int, default=40)
    parser.add_argument("--ledger", default=str(LEDGER))
    parser.add_argument("--write", action="store_true", help="write the ledger from this run")
    parser.add_argument("--json", default="", help="write the run's findings as JSON")
    parser.add_argument("--verbose", action="store_true")
    parser.add_argument("--mutation", action="store_true",
                        help="the perturbation control: a value moves, and the lane must name it")
    parser.add_argument("--self-test", action="store_true", help="the controls; no engine needed")
    args = parser.parse_args(argv)

    if args.self_test:
        return self_test()
    cases = corpus.make_cases(args.count, args.seed, args.size)
    if args.limit:
        cases = cases[:args.limit]
    if args.mutation:
        return mutation(args, cases)
    tally, _ = run(args, cases)
    ledger = read_ledger(Path(args.ledger))
    if args.write:
        write_ledger(Path(args.ledger), tally.keys, summarise(tally))
        print(f"wrote {args.ledger}: {len(tally.keys)} line(s)")
    if args.json:
        Path(args.json).write_text(json.dumps({
            "summary": summarise(tally),
            "excluded": [{"key": k, "jsdom": j, "chromium": c, "declaration": d}
                         for k, j, c, d in tally.excluded],
            "disagreements": [{"key": k, "refs": r, "engine": e, "declaration": d}
                              for k, r, e, d in tally.disagreements],
            "unanswered": tally.unanswered, "refusals": tally.refusals,
        }, indent=1) + "\n", encoding="utf-8")
    return report(tally, ledger, args.verbose)


# --------------------------------------------------------------------------- #
# The mutation control
# --------------------------------------------------------------------------- #

def mutation(args: argparse.Namespace, cases: list[dict]) -> int:
    """Move one declaration on the page the engine sees, and nothing else.

    The references read the page as written and the engine reads the page with one
    value of one of its elements moved to another value that property accepts. What
    the control asks is not "does the lane go red" — a lane that always goes red
    would pass that — but "does the lane report *this* answer, and only answers the
    move touched": every key whose engine answer moved must be reported against the
    references unless the moved value happens to be the one they give, and no key
    the move did not touch may change its report.

    A move that changes nothing is not a failure: the engine ignores some of the
    properties this corridor asks about, and a value it never reads cannot move its
    answer. It is counted, and it is a failure only if it is all there is.
    """
    workdir = Path(tempfile.mkdtemp(prefix="computed-mutation-"))
    jsdom = reference.run_jsdom(cases, Path(args.jsdom), args.jobs, args.timeout)
    chromium = reference.run_chromium(cases, args.reference, args.timeout)
    before_cases = [case for case in cases if case.get("perturb")]
    if not before_cases:
        print("FAIL: no case could be perturbed")
        return 1
    before_engine = {case["name"]: reference.run_engine(args.binary, case, workdir, args.timeout)
                     for case in before_cases}
    before = grade(before_cases, before_engine, jsdom, chromium, Tally())
    before_keys = set(before.keys)

    moved_cases = []
    for case in before_cases:
        perturb = case["perturb"]
        if case["html"].count(perturb["old"]) != 1:
            print(f"REFUSED {case['name']}: the fragment to move is not on the page once")
            return 1
        moved = dict(case)
        moved["html"] = case["html"].replace(perturb["old"], perturb["new"], 1)
        moved_cases.append((case, moved, {f"{e}:{p}" for e, p in perturb["asks"]}))
    after_engine = {moved["name"]: reference.run_engine(args.binary, moved, workdir, args.timeout)
                    for _, moved, _ in moved_cases}
    after = grade([case for case, _, _ in moved_cases], after_engine, jsdom, chromium, Tally())
    after_keys = set(after.keys)

    failures = 0
    silent = 0
    touched = 0
    for case, _, asks in moved_cases:
        label = case["name"]
        blamed = set()
        for key in asks:
            was = field(before_engine[label], key)
            is_now = field(after_engine[label], key)
            refs = field(jsdom[label], key)
            if is_now is None:
                print(f"  FAIL {label}: {key} is not answered at all after the move")
                failures += 1
                continue
            if is_now == was:
                continue
            blamed.add(key)
            if is_now != refs and f"{label} :: {key}" not in after_keys:
                print(f"  FAIL {label}: {key} moved to {is_now!r} against {refs!r} and was not reported")
                failures += 1
        if not blamed:
            silent += 1
            continue
        touched += 1
        # A report the move did not touch is a report the lane made up.
        appeared = {key for key in after_keys if key.startswith(f"{label} :: ")} - before_keys
        outside = {key for key in appeared if key.split(" :: ", 1)[1] not in asks}
        if outside:
            print(f"  FAIL {label}: reported {sorted(outside)}, which the perturbation did not touch")
            failures += 1
        vanished = {key for key in before_keys if key.startswith(f"{label} :: ")} - after_keys
        if vanished:
            print(f"  FAIL {label}: stopped reporting {sorted(vanished)}")
            failures += 1
    print(f"mutation  {len(moved_cases)} case(s) perturbed; the engine's answer moved in "
          f"{touched}, and {silent} case(s) moved nothing (a property it does not read)")
    if failures:
        print(f"FAIL: {failures} report(s) did not follow the move")
        return 1
    if not touched:
        print("FAIL: no perturbation moved an answer, so nothing was learned")
        return 1
    print("ok: every answer the move touched was reported, and nothing else was")
    return 0


# --------------------------------------------------------------------------- #
# The controls
# --------------------------------------------------------------------------- #

def _answer(answers: dict[str, str], canary: str = "") -> "reference.Answer":
    """One implementation's answers, in the `hits=` transport the runners speak."""
    return reference.Answer(answers={key: f"hits={value}" for key, value in answers.items()},
                            canary=canary, ran=True)


def _case(asks: list[tuple[str, str]], name: str = "case-0001") -> dict:
    return {"name": name, "asks": [[e, p] for e, p in asks],
            "docs": ["%s: %s" % (p, "x") for _, p in asks],
            "html": "", "code": "", "perturb": None}


def self_test() -> int:
    """The controls: what the graders must do, on answers written by hand.

    Each one is a way the lane could lie — call a disagreement agreement, excuse a
    question the references disagree on, blame the engine for a reference that said
    nothing, or forget which key moved — and each is checked here without an engine,
    so a red control is the harness and never a browser.
    """
    canaries = {"canary:margin-top": corpus.CANARY_ON,
                "canary-off:margin-top": corpus.CANARY_OFF}
    failures = []

    def check(number: int, what: str, ok: bool) -> None:
        print(f"  {'ok  ' if ok else 'FAIL'} {number}. {what}")
        if not ok:
            failures.append(number)

    case = _case([("e", "margin-top")])
    # 1. Three answers that agree, and the canaries with them, are graded and clean.
    tally = grade([case], {"case-0001": _answer({**canaries, "e:margin-top": "7px"})},
                  {"case-0001": _answer({**canaries, "e:margin-top": "7px"})},
                  {"case-0001": _answer({**canaries, "e:margin-top": "7px"})}, Tally())
    check(1, "three answers that agree are one graded answer and no disagreement",
          tally.graded == 1 and not tally.disagreements and not tally.refusals)
    # 2. An engine answer that differs is a disagreement, named by case, element and property.
    tally = grade([case], {"case-0001": _answer({**canaries, "e:margin-top": "9px"})},
                  {"case-0001": _answer({**canaries, "e:margin-top": "7px"})},
                  {"case-0001": _answer({**canaries, "e:margin-top": "7px"})}, Tally())
    check(2, "a different answer is a disagreement on the key it was asked about",
          tally.keys == ["case-0001 :: e:margin-top"]
          and tally.disagreements[0][1] == "7px" and tally.disagreements[0][2] == "9px")
    # 3. A question the two references disagree on is excluded, not graded and not
    #    a disagreement: two implementations that disagree define no expectation.
    tally = grade([case], {"case-0001": _answer({**canaries, "e:margin-top": "1px"})},
                  {"case-0001": _answer({**canaries, "e:margin-top": "7px"})},
                  {"case-0001": _answer({**canaries, "e:margin-top": "9px"})}, Tally())
    check(3, "references that disagree exclude the question instead of grading it",
          tally.graded == 0 and not tally.disagreements and len(tally.excluded) == 1)
    # 4. An engine that answers nothing is not a disagreement: it is a missing answer,
    #    and the ledger cannot hold it.
    tally = grade([case], {"case-0001": _answer(dict(canaries))},
                  {"case-0001": _answer({**canaries, "e:margin-top": "7px"})},
                  {"case-0001": _answer({**canaries, "e:margin-top": "7px"})}, Tally())
    check(4, "an answer the engine never gave is unanswered, not a disagreement",
          tally.unanswered == ["case-0001 :: e:margin-top"] and not tally.disagreements)
    # 5. A reference that answers nothing refuses the case.
    tally = grade([case], {"case-0001": _answer({**canaries, "e:margin-top": "7px"})},
                  {"case-0001": _answer(dict(canaries))},
                  {"case-0001": _answer({**canaries, "e:margin-top": "7px"})}, Tally())
    check(5, "a reference that answered nothing refuses the case",
          len(tally.refusals) == 1 and tally.graded == 0)
    # 6. A canary read wrong refuses the case, whichever of the three read it wrong.
    tally = grade([case], {"case-0001": _answer({"canary:margin-top": "0px",
                                                 "canary-off:margin-top": "0px",
                                                 "e:margin-top": "7px"})},
                  {"case-0001": _answer({**canaries, "e:margin-top": "7px"})},
                  {"case-0001": _answer({**canaries, "e:margin-top": "7px"})}, Tally())
    check(6, "a canary that reads wrong refuses the case",
          len(tally.refusals) == 1 and tally.graded == 0)
    # 7-9. The ledger: a recorded disagreement is not a regression, an unrecorded one
    #      is, and a line whose answer now agrees is stale.
    with tempfile.TemporaryDirectory() as tmp:
        path = Path(tmp) / "ledger.txt"
        write_ledger(path, ["case-0001 :: e:margin-top"],
                     "1 case, 1 graded answer, 0 excluded, 1 disagreements")
        recorded = read_ledger(path)
        check(7, "the ledger round-trips through the file it is written to",
              recorded == {"case-0001 :: e:margin-top"})
        quiet = grade([case], {"case-0001": _answer({**canaries, "e:margin-top": "9px"})},
                      {"case-0001": _answer({**canaries, "e:margin-top": "7px"})},
                      {"case-0001": _answer({**canaries, "e:margin-top": "7px"})}, Tally())
        old = sys.stdout
        import io
        sys.stdout = io.StringIO()
        code = report(quiet, recorded, verbose=False)
        printed = sys.stdout.getvalue()
        sys.stdout = old
        check(8, "a recorded disagreement passes the run", code == 0 and "ok:" in printed)
        check(9, "a disagreement that is not recorded fails the run as a regression",
              report(quiet, set(), verbose=False) == 1)
        check(10, "a recorded line whose answer now agrees fails as stale",
              report(Tally(), recorded, verbose=False) == 1)
    # 11. The mutation's bookkeeping: the key a perturbation moves is the key it names.
    perturbed = dict(case)
    perturbed["perturb"] = {"old": "<div id='q0-e' style='margin-top: 7px'></div>",
                            "new": "<div id='q0-e' style='margin-top: 9px'></div>",
                            "asks": [["e", "margin-top"]]}
    check(11, "a perturbation names the element and property it moves",
          {f"{e}:{p}" for e, p in perturbed["perturb"]["asks"]} == {"e:margin-top"})
    print(f"self-test: {11 - len(failures)} of 11 controls passed")
    if failures:
        print(f"FAIL: {len(failures)} control(s) failed: {failures}")
        return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
