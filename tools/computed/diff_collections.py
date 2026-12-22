"""The collections differential: the objects a tree hands out, not the tree, three ways.

A DOM hands out objects, not only elements: `classList` and `relList` are
`DOMTokenList`s that rewrite an attribute as tokens are added, `attributes` is a
`NamedNodeMap` whose items are `Attr` nodes, `dataset` is a `DOMStringMap` that
mirrors `data-*`, and the collections a query returns are either live
(`children`, `getElementsByClassName`, `childNodes`) or static
(`querySelectorAll`). This lane asks this engine, jsdom's and Blink's the same
questions about those objects and grades an answer only where the two references
agree.

    make diff-collections              # the lane, against the ledger
    make diff-collections-write        # write the ledger from a run
    make diff-collections-mutation     # token, toggle, HTML and style iterator controls must be named
    python3 tools/computed/diff_collections.py --self-test

The corpus is `tools/computed/collection_objects.py`; the grading, the ledger and the report
are `tools/computed/grading.py`, shared with the four CSSOM lanes so that what
"the two references agree" means is written down once.
"""

from __future__ import annotations

import argparse
import hashlib
import json
import sys
import tempfile
from pathlib import Path

REPO = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "selectors"))
sys.path.insert(0, str(Path(__file__).resolve().parent))

import collection_objects                     # noqa: E402  (the corpus)
import diff_selectors as reference            # noqa: E402  (the two references, and the engine)
import grading                                # noqa: E402  (the half the three lanes share)

LEDGER = REPO / "tests" / "computed" / "collections-ledger.txt"

LEDGER_HEADER = [
    "# The collection answers this engine gives that its two references, agreeing",
    "# each other, do not. One `case :: subject:question` per line.",
    "# A debt, not a scoreboard: it may only fall; a line whose answer has started",
    "# agreeing fails the run until it is deleted, and a disagreement that is not",
    "# here fails as a REGRESSION. `make diff-collections-write` writes it from a",
    "# run, and a person reads what it wrote.",
]


def write_ledger(path: Path, keys: list[str], summary: str) -> None:
    grading.write_ledger(path, keys, summary, LEDGER_HEADER)


def run(args: argparse.Namespace, cases: list[dict]) -> tuple[grading.Tally, dict]:
    workdir = Path(tempfile.mkdtemp(prefix="collections-"))
    engine = {case["name"]: reference.run_engine(args.binary, case, workdir, args.timeout)
              for case in cases}
    jsdom = reference.run_jsdom(cases, Path(args.jsdom), args.jobs, args.timeout)
    chromium = reference.run_chromium(cases, args.reference, args.timeout)
    tally = grading.grade(cases, engine, jsdom, chromium, grading.Tally(), collection_objects.CANARY)
    return tally, {"engine": engine, "jsdom": jsdom, "chromium": chromium}


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--count", type=int, default=200)
    parser.add_argument("--seed", type=int, default=1)
    parser.add_argument("--limit", type=int, default=0)
    parser.add_argument("--binary", default=str(REPO / "build" / "litebird"))
    parser.add_argument("--jsdom", default=str(REPO / "build" / "jsdom"))
    parser.add_argument("--reference", default=str(REPO / "build" / "reference"))
    parser.add_argument("--jobs", type=int, default=2)
    parser.add_argument("--timeout", type=int, default=40)
    parser.add_argument("--ledger", default=str(LEDGER))
    parser.add_argument("--write", action="store_true")
    parser.add_argument("--json", default="")
    parser.add_argument("--verbose", action="store_true")
    parser.add_argument("--mutation", action="store_true")
    parser.add_argument("--self-test", action="store_true")
    args = parser.parse_args(argv)

    if args.self_test:
        return self_test()
    cases = collection_objects.make_cases(args.count, args.seed)
    if args.limit:
        cases = cases[:args.limit]
    if args.mutation:
        print("class-token control:", flush=True)
        if mutation(args, cases):
            return 1
        print("toggleAttribute control:", flush=True)
        if mutation(args, toggle_mutations(cases)):
            return 1
        print("HTMLCollection iterator control:", flush=True)
        if mutation(args, iteration_mutations(cases)):
            return 1
        print("CSSStyleDeclaration iterator control:", flush=True)
        return mutation(args, style_mutations(cases))
    tally, raws = run(args, cases)
    # A question that throws in *all three* implementations measures nothing: it is
    # a question the corpus asked wrongly — a helper it does not have, a call that
    # cannot be made — and it would agree with itself for ever. Phase 881's corpus
    # had one (`texts` reading an undefined name) and it was invisible: three
    # implementations answering `!ReferenceError` agree, and the ledger stays empty.
    # An error *question* is the one kind that is meant to throw.
    vacuous = grading.vacuous(cases, raws["engine"], raws["jsdom"], raws["chromium"],
                              exempt=("throw",))
    if vacuous:
        for line in vacuous[:12]:
            print(f"FAIL {line}: throws in all three implementations, so it measures nothing")
        print(f"FAIL: {len(vacuous)} question(s) throw everywhere; fix the corpus, "
              f"not the ledger")
        return 1
    ledger = grading.read_ledger(Path(args.ledger))
    if args.write:
        write_ledger(Path(args.ledger), tally.keys, grading.summarise(tally))
        print(f"wrote {args.ledger}: {len(tally.keys)} line(s)")
    if args.json:
        Path(args.json).write_text(json.dumps({
            "summary": grading.summarise(tally),
            "excluded": [{"key": k, "jsdom": j, "chromium": c, "list": d}
                         for k, j, c, d in tally.excluded],
            "disagreements": [{"key": k, "refs": r, "engine": e, "list": d}
                              for k, r, e, d in tally.disagreements],
            "unanswered": tally.unanswered, "refusals": tally.refusals,
        }, indent=1) + "\n", encoding="utf-8")
    return grading.report(tally, ledger, args.verbose)


def toggle_mutations(cases: list[dict]) -> list[dict]:
    """Force the first toggle to be a no-op on the engine's page only."""
    return [dict(case, perturb={
        "field": "code",
        "old": "var a = e.toggleAttribute('data-flag');",
        "new": "var a = e.toggleAttribute('data-flag', false);",
        "asks": [["col", "read:toggle-cycle"]],
    }) for case in cases]


def iteration_mutations(cases: list[dict]) -> list[dict]:
    """Snapshot the collection before the append on the engine's page only."""
    return [dict(case, perturb={
        "field": "code",
        "old": "var growing = list[Symbol.iterator]();",
        "new": "var growing = Array.from(list)[Symbol.iterator]();",
        "asks": [["col", "read:hc-append-before-next"]],
    }) for case in cases]


def style_mutations(cases: list[dict]) -> list[dict]:
    """Snapshot one style collection before a write on the engine's page only."""
    return [dict(case, perturb={
        "field": "code",
        "old": "var styleIt = style[Symbol.iterator]();",
        "new": "var styleIt = Array.from(style)[Symbol.iterator]();",
        "asks": [["col", "read:csd-append-before-next"]],
    }) for case in cases]


def mutation(args: argparse.Namespace, cases: list[dict]) -> int:
    """Perturb a token, toggle or iterator on the page the engine alone reads.

    The references read the page as written and the engine reads the page with
    one element carrying another list of the same group (a second value its
    property takes). Every answer whose engine value moved has to be reported
    unless the moved value is the one the references give, no answer the move did
    not touch may change its report, and a question the two references disagree
    about is excluded and owes no report at all.
    """
    workdir = Path(tempfile.mkdtemp(prefix="collections-mutation-"))
    chosen = [case for case in cases if case.get("perturb")]
    if not chosen:
        print("FAIL: no case could be perturbed")
        return 1
    jsdom = reference.run_jsdom(chosen, Path(args.jsdom), args.jobs, args.timeout)
    chromium = reference.run_chromium(chosen, args.reference, args.timeout)
    before_engine = {case["name"]: reference.run_engine(args.binary, case, workdir, args.timeout)
                     for case in chosen}
    before = grading.grade(chosen, before_engine, jsdom, chromium, grading.Tally(),
                           collection_objects.CANARY)
    before_keys = set(before.keys)

    moved_cases = []
    for case in chosen:
        perturb = case["perturb"]
        which = perturb.get("field", "html")
        if case[which].count(perturb["old"]) != 1:
            print(f"REFUSED {case['name']}: the element to move is not on the page once")
            return 1
        moved = dict(case)
        moved[which] = case[which].replace(perturb["old"], perturb["new"], 1)
        moved_cases.append((case, moved, {f"{e}:{p}" for e, p in perturb["asks"]}))
    after_engine = {moved["name"]: reference.run_engine(args.binary, moved, workdir, args.timeout)
                    for _, moved, _ in moved_cases}
    after = grading.grade([case for case, _, _ in moved_cases], after_engine, jsdom, chromium,
                          grading.Tally(), collection_objects.CANARY)
    after_keys = set(after.keys)

    failures = 0
    silent = 0
    touched = 0
    for case, _, asks in moved_cases:
        label = case["name"]
        blamed = set()
        for key in asks:
            was = grading.field(before_engine[label], key)
            is_now = grading.field(after_engine[label], key)
            jsdom_text = grading.field(jsdom[label], key)
            chromium_text = grading.field(chromium[label], key)
            if jsdom_text != chromium_text:
                # The two references disagree: the lane excludes this question,
                # and a move in an excluded answer is not a report it owes.
                continue
            refs = jsdom_text
            if is_now is None:
                print(f"  FAIL {label}: {key} is not answered at all after the move")
                failures += 1
                continue
            if is_now == was:
                continue
            blamed.add(key)
            if is_now != refs and f"{label} :: {key}" not in after_keys:
                print(f"  FAIL {label}: {key} moved to {is_now!r} against {refs!r} "
                      f"and was not reported")
                failures += 1
        if not blamed:
            silent += 1
            continue
        touched += 1
        appeared = {key for key in after_keys if key.startswith(f"{label} :: ")} - before_keys
        outside = {key for key in appeared if key.split(" :: ", 1)[1] not in asks}
        if outside:
            print(f"  FAIL {label}: reported {sorted(outside)}, which the move did not touch")
            failures += 1
        # An answer that stops being reported *is* allowed inside the element the
        # move touched: the move may hand the engine the value the references
        # give, and then there is nothing left to report. Outside it, a report
        # that vanishes is the lane losing sight of something it had seen.
        vanished = {key for key in before_keys - after_keys
                    if key.startswith(f"{label} :: ")
                    and key.split(" :: ", 1)[1] not in asks}
        if vanished:
            print(f"  FAIL {label}: stopped reporting {sorted(vanished)}")
            failures += 1
    print(f"mutation  {len(moved_cases)} case(s) perturbed; the engine's answer moved in "
          f"{touched}, and {silent} case(s) moved nothing")
    if failures:
        print(f"FAIL: {failures} report(s) did not follow the move")
        return 1
    if not touched:
        print("FAIL: no perturbation moved an answer, so nothing was learned")
        return 1
    print("ok: every answer the move touched was reported, and nothing else was")
    return 0


def self_test() -> int:
    """The corpus, its isolation and controls; grading is shared with Phase 814."""
    failures = 0

    def check(number: int, what: str, ok: bool) -> None:
        nonlocal failures
        print(f"  {'ok  ' if ok else 'FAIL'} {number}. {what}")
        if not ok:
            failures += 1

    cases = collection_objects.make_cases(10, 1)
    missing: list[str] = []
    stray: list[str] = []
    for case in cases:
        for element, prop in case["asks"]:
            if f"OUT('{element}:{prop} | hits=" not in case["code"]:
                missing.append(f"{case['name']} :: {element}:{prop}")
        asked = {f"{e}:{p}" for e, p in case["asks"]}
        for line in case["code"].splitlines():
            if "OUT('" in line:
                key = line.split("OUT('", 1)[1].split(" | hits=", 1)[0]
                if key not in asked:
                    stray.append(f"{case['name']} :: {key}")
        for element in ("canary", "canary-off"):
            if f'id="{element}"' not in case["html"]:
                missing.append(f"{case['name']}: no {element} on the page")
    check(1, "every answer asked for has a line that prints it, and every line is asked for",
          not missing and not stray)
    check(2, "every page carries both canaries",
          not [case["name"] for case in cases
               if '<div id="canary" style="margin-top: 7px">' not in case["html"]
               or '<div id="canary-off">' not in case["html"]])
    perturbed = [case for case in cases if case.get("perturb")]
    check(3, "most pages can be perturbed, and the text to move is on the page once",
          len(perturbed) >= len(cases) - 1
          and all(case[case["perturb"].get("field", "html")].count(case["perturb"]["old"]) == 1
                  for case in perturbed))
    check(4, "every page carries its ten hosts and its tree, once",
          all(all(case["html"].count(f'<div id="t{n}"') == 1 for n in range(10))
              and case["html"].count('<div id="root">') == 1 for case in cases))
    canaries = {"canary:cssText": "margin-top: 7px;", "canary-off:cssText": "",
                "canary-off:length": "0"}
    case = {"name": "case-0001", "asks": [["col", "read:cl-value"]],
            "decl": {"col:read:cl-value": "cl-value"}, "html": "", "code": "",
            "perturb": None}

    def answer(values: dict[str, str]) -> "reference.Answer":
        return reference.Answer(answers={k: f"hits={v}" for k, v in values.items()},
                                canary="", ran=True)
    good = answer({**canaries, "col:read:cl-value": "a b 2"})
    tally = grading.grade([case], {"case-0001": good}, {"case-0001": good}, {"case-0001": good},
                          grading.Tally(), collection_objects.CANARY)
    check(5, "three answers that agree, canaries included, are graded and clean",
          tally.graded == 1 and not tally.disagreements and not tally.refusals)
    toggle_keys = {f"col:read:{name}" for name, _ in collection_objects.TOGGLE_READS}
    toggle_keys.update(f"col:err:{name}" for name, _ in collection_objects.TOGGLE_ERRORS)
    check(6, "all toggle questions appear exactly once in every page and in the vocabulary",
          all(toggle_keys <= {f"{e}:{p}" for e, p in case["asks"]}
              and len(case["asks"]) == len({tuple(ask) for ask in case["asks"]})
              for case in cases)
          and {key.split(":", 2)[2] for key in toggle_keys}
          <= {entry["text"] for entry in collection_objects.vocabulary()})

    iteration_keys = {f"col:read:{name}" for name, _ in collection_objects.ITERATION_READS}
    style_keys = {f"col:read:{name}" for name, _ in collection_objects.STYLE_READS}
    followup_keys = toggle_keys | iteration_keys | style_keys
    # Golden digest of the original 200 cases at seed 1, on main 82135bd.
    # Remove only the appended follow-ups: all old HTML, code, questions and
    # mutation scopes must stay byte-for-byte the same, not just keep a count.
    legacy = []
    for case in collection_objects.make_cases(200, 1):
        old = dict(case)
        old["asks"] = [[e, p] for e, p in case["asks"] if f"{e}:{p}" not in followup_keys]
        old["decl"] = {k: v for k, v in case["decl"].items() if k not in followup_keys}
        old["code"] = "\n".join(line for line in case["code"].splitlines()
                                  if not any(line.startswith(f"OUT('{key} | hits=")
                                             for key in followup_keys)) + "\n"
        legacy.append(old)
    digest = hashlib.sha256(json.dumps(legacy, sort_keys=True).encode()).hexdigest()
    check(7, "the original 200 seeded programmes, fixtures and mutation scopes are unchanged",
          digest == "da3d4a4fca8b08edd5b690b0f180b5be25628151e0750e4a9a8f163be47cd87e")

    moved = toggle_mutations(cases)
    check(8, "the toggle control changes one call and scopes only its answer",
          all(case["code"].count(case["perturb"]["old"]) == 1
              and case["perturb"]["asks"] == [["col", "read:toggle-cycle"]]
              for case in moved))
    toggle_case = {"name": "toggle-control", "asks": [["col", "read:toggle-cycle"]],
                   "decl": {"col:read:toggle-cycle": "toggle-cycle"}}
    good_toggle = answer({**canaries, "col:read:toggle-cycle": 'true|""|false|null'})
    bad_toggle = answer({**canaries, "col:read:toggle-cycle": 'false|null|true|'})
    tally = grading.grade([toggle_case], {"toggle-control": bad_toggle},
                          {"toggle-control": good_toggle}, {"toggle-control": good_toggle},
                          grading.Tally(), collection_objects.CANARY)
    check(9, "a wrong toggle result is reported as a disagreement",
          tally.keys == ["toggle-control :: col:read:toggle-cycle"])
    throwing = {"toggle-control": answer({**canaries, "col:read:toggle-cycle": "!TypeError"})}
    check(10, "a toggle read that throws everywhere is refused as vacuous",
          grading.vacuous([toggle_case], throwing, throwing, throwing)
          == ["toggle-control :: col:read:toggle-cycle"])
    check(11, "every page asks all isolated iteration questions once, and the vocabulary names them",
          all(iteration_keys <= {f"{e}:{p}" for e, p in c["asks"]}
              and len(c["asks"]) == len({tuple(ask) for ask in c["asks"]})
              and all(c["code"].count(f"OUT('{key} | hits=") == 1 for key in iteration_keys)
              for c in cases)
          and {name for name, _ in collection_objects.ITERATION_READS}
          <= {entry["text"] for entry in collection_objects.vocabulary()})
    previous = []
    for c in collection_objects.make_cases(200, 1):
        old = dict(c)
        old["asks"] = [[e, p] for e, p in c["asks"] if f"{e}:{p}" not in iteration_keys | style_keys]
        old["decl"] = {k: v for k, v in c["decl"].items() if k not in iteration_keys | style_keys}
        old["code"] = "\n".join(line for line in c["code"].splitlines()
                                  if not any(line.startswith(f"OUT('{key} | hits=")
                                             for key in iteration_keys | style_keys)) + "\n"
        previous.append(old)
    digest = hashlib.sha256(json.dumps(previous, sort_keys=True).encode()).hexdigest()
    check(12, "the 200 seeded-plus-toggle cases from main 66cf073 are unchanged",
          digest == "b0ef8bfdebcfc084b19e03beeacf64f19237fa38af9999f24c3d3838cf400896")
    moved = iteration_mutations(cases)
    check(13, "the iterator control snapshots one call and scopes only its answer",
          all(c["code"].count(c["perturb"]["old"]) == 1
              and c["perturb"]["asks"] == [["col", "read:hc-append-before-next"]]
              for c in moved))
    iter_case = {"name": "iterator-control", "asks": [["col", "read:hc-append-before-next"]]}
    good_iter = {"iterator-control": answer({**canaries, "col:read:hc-append-before-next": "a,b,c,d"})}
    bad_iter = {"iterator-control": answer({**canaries, "col:read:hc-append-before-next": "a,b,c"})}
    tally = grading.grade([iter_case], bad_iter, good_iter, good_iter, grading.Tally(),
                          collection_objects.CANARY)
    check(14, "a snapshot iterator missing the appended child is reported",
          tally.keys == ["iterator-control :: col:read:hc-append-before-next"])
    throwing = {"iterator-control": answer({**canaries, "col:read:hc-append-before-next": "!TypeError"})}
    check(15, "an iteration question throwing everywhere is refused as vacuous",
          grading.vacuous([iter_case], throwing, throwing, throwing)
          == ["iterator-control :: col:read:hc-append-before-next"])
    check(16, "every page asks every isolated style question once, named in the vocabulary",
          all(style_keys <= {f"{e}:{p}" for e, p in c["asks"]}
              and len(c["asks"]) == len({tuple(ask) for ask in c["asks"]})
              and all(c["code"].count(f"OUT('{key} | hits=") == 1 for key in style_keys)
              for c in cases)
          and {name for name, _ in collection_objects.STYLE_READS}
          <= {entry["text"] for entry in collection_objects.vocabulary()})
    previous = []
    for c in collection_objects.make_cases(200, 1):
        old = dict(c)
        old["asks"] = [[e, p] for e, p in c["asks"] if f"{e}:{p}" not in style_keys]
        old["decl"] = {k: v for k, v in c["decl"].items() if k not in style_keys}
        old["code"] = "\n".join(line for line in c["code"].splitlines()
                                  if not any(line.startswith(f"OUT('{key} | hits=")
                                             for key in style_keys)) + "\n"
        previous.append(old)
    digest = hashlib.sha256(json.dumps(previous, sort_keys=True).encode()).hexdigest()
    check(17, "all 200 cases from main aaa30ff, including toggle and HTML iterators, are unchanged",
          digest == "0f8ec8ffff646652374e1914fb0453875576d2d05fb57fb7233e0bfa633a8369")
    moved = style_mutations(cases)
    check(18, "the style iterator control snapshots one call and scopes only its answer",
          all(c["code"].count(c["perturb"]["old"]) == 1
              and c["perturb"]["asks"] == [["col", "read:csd-append-before-next"]]
              for c in moved))
    style_case = {"name": "style-control", "asks": [["col", "read:csd-rule-collection"]]}
    good_style = {"style-control": answer({**canaries, "col:read:csd-rule-collection":
                                           "color,width|true|3|color,width,height"})}
    bad_style = {"style-control": answer({**canaries, "col:read:csd-rule-collection":
                                          "color,width|false|3|color,width,height"})}
    tally = grading.grade([style_case], bad_style, good_style, good_style, grading.Tally(),
                          collection_objects.CANARY)
    check(19, "a rule that hands out a different style object is reported",
          tally.keys == ["style-control :: col:read:csd-rule-collection"])
    throwing = {"style-control": answer({**canaries, "col:read:csd-rule-collection": "!TypeError"})}
    check(20, "a style collection read throwing everywhere is refused as vacuous",
          grading.vacuous([style_case], throwing, throwing, throwing)
          == ["style-control :: col:read:csd-rule-collection"])
    print(f"self-test: {20 - failures} of 20 controls passed")
    if failures:
        print(f"FAIL: {failures} control(s) failed")
        return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
