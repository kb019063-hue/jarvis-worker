#!/usr/bin/env python3
"""Selector matching, asked the same questions in three implementations.

The engine answers a CSS selector three ways — `document.querySelectorAll`,
`Element.matches`, `Element.closest` — and every witness this repository has for
those answers is a test someone here wrote. `tests/wpt` grades the *parsing* of
grid and flexbox; `tools/conformance/verify_svg_class_name.py` checks one
`getElementsByClassName` shape; nothing asks whether the set of elements a
selector picks out is the set the standard picks out. That is a large surface to
leave ungraded: selectors are ~2000 lines in `src/dom/Selector.cpp`, they are on
the path of every style rule in every page, and they are the kind of code where
one wrong branch is invisible until someone reads the specification against it.

So: generate a tree and a selector from the grammar, print the answers in
Litebird, and print the same answers in **two other implementations** —
jsdom's `nwsapi`, and Chromium's Blink. A disagreement is graded only when the
two references *agree with each other*; where they differ, the case is excluded
and counted, because "the references disagree" is a fact about the references
and no evidence about Litebird. That is what makes this an oracle rather than a
scoreboard: no expectation is recorded anywhere, there is nothing to re-run
`--write` on to make a change pass, and a fix cannot be accommodated by editing
a number.

The cases are generated, not stored: the seed and the count are the whole
corpus, so the run is reproducible from two integers and there is no fixture
directory to tune. `tools/selectors/gen_cases.py` says why the trees are made of
five tags and every element carries an id; the short version is that a
differential of selectors must not be a differential of parsers, and the ORDER
line each program prints first is what proves the three engines are looking at
one tree before a single answer is believed.

Usage
-----
    python3 tools/selectors/diff_selectors.py                       # 400 cases
    python3 tools/selectors/diff_selectors.py --self-test           # the controls
    python3 tools/selectors/diff_selectors.py --mutation --count 240  # the perturbed-tree control
    python3 tools/selectors/diff_selectors.py --count 40 --filter case-0007 --verbose
    python3 tools/selectors/diff_selectors.py --write               # refresh the ledger

Exits 0 when every graded selector agrees and when the disagreements are exactly
the ones `tests/selectors/ledger.txt` records; 1 on a new one, on a recorded one
that has healed, on a case the engine could not run, and on a tree the three
engines did not build the same; 2 when a reference could not be installed or run
at all — an oracle that silently ran with one reference is worse than none.
"""

from __future__ import annotations

import argparse
import concurrent.futures
import dataclasses
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

HERE = Path(__file__).resolve().parent
REPO = HERE.parent.parent
sys.path.insert(0, str(HERE))
sys.path.insert(0, str(REPO / "tools" / "reference"))
sys.path.insert(0, str(REPO / "tools" / "conformance"))

import gen_cases                                     # noqa: E402  the corpus *is* this
from diff_reference import reference_root              # noqa: E402  the Chromium installer
from run_dom_conformance import JSDOM_VERSION, ensure_jsdom  # noqa: E402  the jsdom installer

CORPUS = REPO / "tests" / "selectors"
LEDGER = "ledger.txt"
ANSI = re.compile(r"\x1b\[[0-9;]*m")
JSDOM_RUNNER = REPO / "tools" / "conformance" / "jsdom_run.mjs"
CHROMIUM_DRIVER = HERE / "select_ask.cjs"
PAGE_URL = "https://example.test/selector-case.html"
MAX_PAGE_MS = 4000
FIELDS = ("hits", "matches", "closest")
# The constructs the report counts failures against, longest first so `:nth-child`
# is not counted as a bare `:`.
CONSTRUCTS = (":has(", ":is(", ":where(", ":not(", ":nth-last-", ":nth-of-type", ":nth-child",
              ":lang(", ":empty", ":only-child", ":last-child", ":first-child", ":root",
              " ~ ", " + ", " > ", "[", "#e", ":first-of-type", ":last-of-type", ",", "*")


@dataclasses.dataclass
class Answer:
    """What one implementation said about one case."""

    order: str | None = None            # the tree, before any selector was asked
    answers: dict[str, str] = dataclasses.field(default_factory=dict)
    error: str = ""                     # why it cannot be believed, or ""
    ran: bool = True                    # False: the process did not produce output

    @property
    def usable(self) -> bool:
        return self.ran and self.order is not None


def parse_output(text: str) -> tuple[str | None, dict[str, str]]:
    """The ORDER line and the `{selector: answers}` of a program's output.

    The engine colours what it prints to a terminal and the references do not,
    so every line is stripped here before anything is compared: without it every
    case would "differ" by exactly the escape codes, and control 6 in
    `--self-test` is the check that this function does its job.
    """
    order = None
    answers: dict[str, str] = {}
    for raw in ANSI.sub("", text).splitlines():
        line = raw.rstrip()
        if line.startswith("ORDER="):
            order = line[len("ORDER="):]
        elif " | hits=" in line:
            # The selector is the text before the first field, and the three
            # answers keep their names, so a report can say which of them moved.
            selector, _, rest = line.partition(" | hits=")
            answers[selector] = "hits=" + rest
    return order, answers


def split_fields(value: str) -> dict[str, str]:
    """`hits=…, matches=…, closest=…` — a difference is named per question.

    "The answers differ" makes a reader diff two strings by eye; "the `matches`
    answer differs, the other two agree" says the engine's `querySelectorAll` is
    right and its `matches` is not, which is a different function to go read.
    """
    out: dict[str, str] = {}
    for chunk in value.split(" | "):
        name, _, rest = chunk.partition("=")
        out[name] = rest
    return out


# --------------------------------------------------------------------------- #
# The three ways of running one program
# --------------------------------------------------------------------------- #


def run_engine(binary: str, case: dict, workdir: Path, timeout: int) -> Answer:
    """Litebird, one process per case: `--run-script` is the whole interface."""
    stem = case["name"]
    page = workdir / f"{stem}.html"
    script = workdir / f"{stem}.js"
    page.write_text(case["html"], encoding="utf-8")
    script.write_text(case["code"], encoding="utf-8")
    try:
        done = subprocess.run([binary, "--run-script", str(script), str(page)],
                              capture_output=True, timeout=timeout)
    except subprocess.TimeoutExpired:
        return Answer(error=f"the page did not finish inside {timeout}s", ran=False)
    except OSError as error:
        return Answer(error=f"the engine could not be run: {error}", ran=False)
    text = done.stdout.decode("utf-8", "replace")
    order, answers = parse_output(text)
    error = ""
    if done.returncode != 0:
        tail = [line for line in ANSI.sub("", done.stderr.decode("utf-8", "replace")).splitlines()
                if line.strip()]
        error = f"exited {done.returncode}" + (f": {tail[-1][:160]}" if tail else "")
    return Answer(order=order, answers=answers, error=error, ran=bool(text.strip()))


def run_jsdom(cases: list[dict], jsdom_dir: Path, jobs: int, timeout: int) -> dict[str, Answer]:
    """jsdom, in batches of 40 per node process, through the DOM corpus's runner.

    `tools/conformance/jsdom_run.mjs` is the same reference the DOM scoreboard is
    recorded with, and it is handed the same program text: it prints what
    `console.log` is given, and the case's `OUT` is defined to print. A case
    whose script throws is still read for the lines it got out first, because
    one unanswerable selector should cost that selector and not the case.
    """
    ensure_jsdom(jsdom_dir)
    batches = [cases[i:i + 40] for i in range(0, len(cases), 40)]

    def one(batch: list[dict]) -> list[tuple[str, Answer]]:
        request = json.dumps({"url": PAGE_URL, "max_ms": MAX_PAGE_MS,
                              "cases": [{"html": c["html"], "code": c["code"]} for c in batch]})
        try:
            done = subprocess.run(["node", str(JSDOM_RUNNER), str(jsdom_dir)],
                                  input=request.encode("utf-8"), capture_output=True,
                                  timeout=timeout * max(1, len(batch)))
        except subprocess.TimeoutExpired:
            return [(c["name"], Answer(error="the reference process did not finish", ran=False))
                    for c in batch]
        if done.returncode != 0:
            tail = done.stderr.decode("utf-8", "replace").strip()[-200:]
            return [(c["name"], Answer(error=f"jsdom failed: {tail}", ran=False)) for c in batch]
        out = []
        for case, answer in zip(batch, json.loads(done.stdout.decode("utf-8"))):
            order, answers = parse_output(answer.get("output") or "")
            out.append((case["name"], Answer(order=order, answers=answers,
                                             error=answer.get("error") or "")))
        return out

    with concurrent.futures.ThreadPoolExecutor(max_workers=max(1, jobs)) as pool:
        return dict(pair for batch in pool.map(one, batches) for pair in batch)


def run_chromium(cases: list[dict], reference_dir: str, timeout: int) -> dict[str, Answer]:
    """Blink, one browser for the whole run, in its own context per case.

    The install is the one `make reference-diff` uses, so this oracle needs no
    package of its own and measures the same Chromium build the layout oracle
    measures. `tools/selectors/select_ask.cjs` collects `OUT` into an array
    instead of printing it, because that is what a page evaluated over the
    debugging protocol can hand back.
    """
    version = reference_root(reference_dir)
    if not version:
        raise RuntimeError(f"no Chromium in {reference_dir}, and npm could not put one there")
    with tempfile.TemporaryDirectory(prefix="selectors-") as tmp:
        cases_file = Path(tmp) / "cases.json"
        out_file = Path(tmp) / "chromium.json"
        cases_file.write_text(json.dumps({"cases": cases}), encoding="utf-8")
        env = dict(os.environ)
        env["NODE_PATH"] = os.path.join(reference_dir, "node_modules")
        libdir = os.path.join(reference_dir, "lib", "lib")
        if os.path.isdir(libdir):
            env["LD_LIBRARY_PATH"] = libdir + (":" + env["LD_LIBRARY_PATH"]
                                               if env.get("LD_LIBRARY_PATH") else "")
        node = shutil.which("node")
        if not node:
            raise RuntimeError("node is not installed, so the reference engine cannot be run")
        done = subprocess.run([node, str(CHROMIUM_DRIVER), "--cases", str(cases_file),
                               "--out", str(out_file)], env=env, cwd=str(REPO),
                              capture_output=True, text=True, timeout=timeout * max(1, len(cases)))
        if not out_file.exists():
            raise RuntimeError(f"the reference driver failed ({done.returncode}): "
                               f"{done.stderr.strip()[-300:]}")
        payload = json.loads(out_file.read_text(encoding="utf-8"))
    answers: dict[str, Answer] = {}
    for name, entry in payload.get("answers", {}).items():
        if "error" in entry and not entry.get("output"):
            answers[name] = Answer(error=str(entry["error"]), ran=False)
            continue
        order, parsed = parse_output(entry.get("output") or "")
        answers[name] = Answer(order=order, answers=parsed, error=entry.get("error") or "")
    return answers


# --------------------------------------------------------------------------- #
# One case, three answers, one verdict per selector
# --------------------------------------------------------------------------- #


@dataclasses.dataclass
class Outcome:
    graded: int = 0
    failures: list[tuple[str, str]] = dataclasses.field(default_factory=list)
    excluded: list[tuple[str, str]] = dataclasses.field(default_factory=list)
    refused: list[tuple[str, str]] = dataclasses.field(default_factory=list)


def grade_case(case: dict, engine: Answer, refs: dict[str, Answer],
               requested: tuple[str, ...]) -> Outcome:
    """Compare the engine with the references the references agree about.

    A reference that could not answer costs that selector, and no more: cases
    are not graded on the strength of the silence. The exception is the tree
    itself — if the ORDER line differs, nothing below it can be read as a
    selector difference, and the case is refused instead. That is the parser
    question, and `make conformance` and `make diff-trees` own it.
    """
    out = Outcome()
    selectors = case["selectors"]
    # A reference that was asked for and did not answer is not permission to
    # grade against what is left: an oracle that quietly runs with one
    # reference has stopped being a differential and started being an opinion.
    # Only `--no-jsdom` / `--no-chromium` may narrow the set, and they say so.
    silent = [name for name in requested if name not in refs or not refs[name].usable]
    usable = {name: answer for name, answer in refs.items() if answer.usable}
    if silent:
        out.refused.append((case["name"], "the reference it asked for did not answer: "
                            + "; ".join(f"{name}: {refs.get(name).error if refs.get(name) else 'absent'}"
                                        for name in silent)))
        return out
    if not usable:
        out.refused.append((case["name"],
                            "no reference answered it ("
                            + "; ".join(f"{n}: {a.error}" for n, a in refs.items()) + ")"))
        return out
    if not engine.usable:
        out.refused.append((case["name"], f"the engine printed no answer at all"
                            f"{': ' + engine.error if engine.error else ''}"))
        return out
    reference_orders = {name: answer.order for name, answer in usable.items()}
    if len(set(reference_orders.values())) > 1:
        out.excluded.append((case["name"], "the references do not agree on the tree"))
        return out
    tree = next(iter(reference_orders.values()))
    if engine.order != tree:
        out.refused.append((case["name"],
                            f"the tree itself differs: the engines list "
                            f"{len((engine.order or '').split(',')) if engine.order else 0} "
                            f"elements, the references {len(tree.split(','))} "
                            f"— a parser question, so no selector answer here is graded"))
        return out

    for selector in selectors:
        given = {name: answer.answers.get(selector) for name, answer in usable.items()}
        answered = {name: value for name, value in given.items() if value is not None}
        if not answered:
            out.excluded.append((f"{case['name']} :: {selector}",
                                 "no reference could answer it: "
                                 + "; ".join(f"{n}: {a.error}" for n, a in usable.items()
                                             if a.error)[:180]))
            continue
        if len(set(answered.values())) > 1:
            out.excluded.append((f"{case['name']} :: {selector}",
                                 "the references differ among themselves ("
                                 + "; ".join(f"{n}={v[:40]}" for n, v in answered.items())
                                 + ")"))
            continue
        expected = next(iter(answered.values()))
        if all(part.split("=", 1)[-1].startswith("THREW:") for part in expected.split(" | ")):
            # Every implementation rejects it, which is a fact about my grammar and
            # not about anybody: counting it as agreement would let an unsupported
            # construct hide inside the pass total.
            out.excluded.append((f"{case['name']} :: {selector}",
                                 "no implementation can parse it, so it grades nothing: "
                                 + expected[:80]))
            continue
        out.graded += 1
        actual = engine.answers.get(selector)
        key = f"{case['name']} :: {selector}"
        if actual is None:
            out.failures.append((key, "the engine printed nothing for it"
                                 + (f" ({engine.error})" if engine.error else "")))
            continue
        if actual == expected:
            continue
        want, got = split_fields(expected), split_fields(actual)
        which = [field for field in FIELDS if want.get(field) != got.get(field)]
        detail = "; ".join(f"the {field} answer is {got.get(field, 'absent')!r}, "
                           f"the references say {want.get(field, 'absent')!r}"
                           for field in (which or list(FIELDS)))
        out.failures.append((key, detail))
    return out


# --------------------------------------------------------------------------- #
# The ledger, and what may be said about it
# --------------------------------------------------------------------------- #


def read_ledger(path: Path) -> set[str]:
    if not path.is_file():
        return set()
    return {line.strip() for line in path.read_text(encoding="utf-8").splitlines()
            if line.strip() and not line.startswith("#")}


def write_ledger(path: Path, keys: list[str], summary: str) -> None:
    """`make diff-selectors-write`, and nothing else, touches this file."""
    header = [
        "# The selector answers this engine gives that its two references, agreeing",
        "# with each other, do not. One `case :: selector` per line. A debt, not a",
        "# scoreboard: it may only fall; a line whose answer has started agreeing",
        "# fails the run until it is deleted, and a disagreement that is not here",
        "# fails as a REGRESSION. `make diff-selectors-write` writes it from a run,",
        "# and nothing else.",
        f"# Last written: {summary}.",
    ]
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text("\n".join(header) + "\n" + "\n".join(sorted(keys)) + "\n",
                    encoding="utf-8")


def constructs(selector: str) -> list[str]:
    """The constructs a selector uses, for the report's tally.

    A failure is counted against everything it contains, which is deliberately
    over-eager: `:nth-child` inside a `:not` is both, and a row that shows up
    under two headings is a hint to read both, not a double report.
    """
    return [token.strip() or "descendant" for token in CONSTRUCTS if token in selector]


# --------------------------------------------------------------------------- #
# The controls
# --------------------------------------------------------------------------- #


def self_test() -> int:
    """Nine judgements about made-up answers, whose right answers are known.

    Nothing here needs an engine: the controls are about the comparing, because
    the failure a differential oracle can have that no other kind can is to
    grade nothing and report it as agreement. Control 8 is the one that dies
    first if `--no-jsdom`/`--no-chromium` ever quietly runs with one reference;
    control 7 is the one that dies if an unanswerable selector starts being
    counted as a pass.
    """
    case = {"name": "case-0001", "selectors": ["div .a", "p > span", "x:y(z)", "a.b"],
            "html": "", "code": "", "ids": []}
    engine_ok = Answer(order="e1,e2", answers={"div .a": "hits=e1 | matches=e1 | closest=e1",
                                               "p > span": "hits=e2 | matches=- | closest=e2",
                                               # A selector no implementation accepts: it
                                               # grades nothing, and saying "agree" about
                                               # three SyntaxErrors would be a lie.
                                               "x:y(z)": "hits=THREW:SyntaxError | "
                                                         "matches=THREW:SyntaxError | "
                                                         "closest=THREW:SyntaxError",
                                               "a.b": "hits=- | matches=- | closest=-,-"})
    ref = lambda **over: Answer(order=over.get("order", "e1,e2"),
                                answers={**engine_ok.answers, **over.get("answers", {})},
                                error=over.get("error", ""), ran=over.get("ran", True))
    checks: list[tuple[str, bool]] = []

    def check(name: str, ok: bool) -> None:
        checks.append((name, ok))

    # 1. three agree
    BOTH = ("chromium", "jsdom")
    one = grade_case(case, engine_ok, {"jsdom": ref(), "chromium": ref()}, BOTH)
    check("agreement grades as agreement, and nothing-parseable is not graded",
          one.graded == 3 and not one.failures
          and any("no implementation can parse it" in why for _k, why in one.excluded))
    # 2. one id differs in one field of one selector
    bad = Answer(order="e1,e2", answers={**engine_ok.answers,
                                         "div .a": "hits=e1,e2 | matches=e1 | closest=e1"})
    two = grade_case(case, bad, {"jsdom": ref(), "chromium": ref()}, BOTH)
    check("one extra id in one answer is a failure",
          len(two.failures) == 1 and "the hits answer is" in two.failures[0][1]
          and "matches" not in two.failures[0][1])
    # 3. the references differ among themselves → excluded, and not graded
    three = grade_case(case, bad, {"jsdom": ref(),
                                   "chromium": ref(answers={"div .a": "hits=e2 | matches=e1 | closest=e1"})}, BOTH)
    check("a difference between the references is not a verdict",
          not three.failures and any("differ among themselves" in why for _k, why in three.excluded)
          and three.graded == 2)
    # 4. the engine said nothing at all
    four = grade_case(case, Answer(ran=False, error="exited 70"), {"jsdom": ref(), "chromium": ref()}, BOTH)
    check("a refusal is not a pass", not four.graded and not four.failures and len(four.refused) == 1)
    # 5. no reference answered at all
    five = grade_case(case, engine_ok, {"jsdom": Answer(ran=False), "chromium": Answer(ran=False)}, BOTH)
    check("no reference at all refuses the case instead of passing it",
          not five.graded and not five.failures and len(five.refused) == 1)
    # 6. the colours the engine prints with are not part of the answer
    coloured = "\n".join(
        f"\x1b[1;32m{line}\x1b[0m" for line in
        ["ORDER=e1,e2"] + [f"{sel} | {val}" for sel, val in engine_ok.answers.items()])
    order, answers = parse_output(coloured)
    check("an ANSI-painted answer equals a plain one",
          order == "e1,e2" and answers == engine_ok.answers)
    # 7. the engine stopped half way through: the rest is a failure, not a pass
    half = Answer(order="e1,e2", answers={"div .a": engine_ok.answers["div .a"]})
    seven = grade_case(case, half, {"jsdom": ref(), "chromium": ref()}, BOTH)
    check("a selector the engine never answered is a failure",
          len(seven.failures) == 2 and all("printed nothing" in why for _k, why in seven.failures)
          and any("x:y(z)" in key for key, _why in seven.excluded))
    # 8. a different tree is refused, and no selector is graded on top of it
    eight = grade_case(case, Answer(order="e1", answers=engine_ok.answers),
                      {"jsdom": ref(), "chromium": ref()}, BOTH)
    check("a case whose tree differs is refused, not graded",
          not eight.graded and not eight.failures and any("tree itself differs" in why
                                                          for _k, why in eight.refused))
    # 9. the generator is a function of its seed, and its trees are the tags said
    a = gen_cases.make_case(7, 3)
    b = gen_cases.make_case(7, 3)
    tags = set(re.findall(r"<(/?\w+)", a["html"]))
    check("the same seed and number give the same case, in five tags only",
          a == b and tags <= {"/html", "/head", "/body", "/title", "html", "head", "title",
                              "body", *gen_cases.TAGS, *(f"/{t}" for t in gen_cases.TAGS)})
    # 10. a reference that went quiet is refused, not dropped: this is the check
    # that the oracle cannot be narrowed to one implementation by an install
    # that failed.
    ten = grade_case(case, engine_ok, {"jsdom": ref()}, BOTH)
    check("a reference that did not answer is refused, not graded alone",
          not ten.graded and len(ten.refused) == 1 and "did not answer" in ten.refused[0][1])

    width = max(len(name) for name, _ in checks)
    failed = 0
    print("Controls (made-up answers, right answers known by construction):")
    for name, ok in checks:
        print(f"  {name:<{width}}  {'ok' if ok else 'FAIL'}")
        failed += 0 if ok else 1
    print(f"  {len(checks) - failed}/{len(checks)} controls pass")
    return 1 if failed else 0


# --------------------------------------------------------------------------- #
# The mutation control: the same run, with one implementation's tree perturbed
# --------------------------------------------------------------------------- #


def mutation_control(args, cases: list[dict], references_dir: str, ledger: set[str]) -> int:
    """Prove the differential catches a wrong answer from a real engine.

    The engine is handed a page in which the class `alpha` has been renamed,
    while the two references get the page as generated. So every answer the
    engine gives for a selector touching `.alpha` is now the answer for a tree
    that is not the one the references describe — a wrong answer of a kind and
    volume no hand-written case could fake, and the ids and their order are
    untouched, so the case is still graded: a differential that noticed the
    perturbation only through the ORDER line would have caught the wrong thing.

    What this does NOT show is that Litebird is wrong about anything; the engine
    is reading a different document on purpose. The claim is the narrower one a
    test needs — that a disagreement between the engine and two agreeing
    references reaches the report instead of being swallowed. "Swallowed" is
    decided against a second, dumber comparison done here: for each case, each
    selector whose two references agree and whose engine answer differs from
    that, counted straight off the strings. The control fails unless the
    harness's own failure list covers all of it, and unless the mutation was
    exercised at all.
    """
    workdir = Path(tempfile.mkdtemp(prefix="selectors-mutation-"))
    refs: dict[str, dict[str, Answer]] = {}
    try:
        if not args.no_jsdom:
            refs["jsdom"] = run_jsdom(cases, Path(args.jsdom_dir), max(1, args.jobs), args.timeout)
        if not args.no_chromium:
            refs["chromium"] = run_chromium(cases, references_dir, args.timeout)
        requested = tuple(sorted(refs))
        if len(requested) < 2:
            print("mutation control: it needs both references, or it proves nothing",
                  file=sys.stderr)
            return 2

        def engine_of(case: dict) -> tuple[str, Answer]:
            moved = dict(case)
            moved["html"] = case["html"].replace("alpha", "alphb")
            return case["name"], run_engine(args.binary, moved, workdir, args.timeout)

        with concurrent.futures.ThreadPoolExecutor(max_workers=max(1, args.jobs)) as pool:
            engines = dict(pool.map(engine_of, cases))

        direct: set[str] = set()
        refused: list[str] = []
        for case in cases:
            answers = {name: ref[case["name"]] for name, ref in refs.items()}
            orders = {name: ref.order for name, ref in answers.items()}
            if len(set(orders.values())) > 1 or engines[case["name"]].order != next(iter(orders.values())):
                refused.append(case["name"])
                continue
            engine = engines[case["name"]]
            for selector in case["selectors"]:
                given = {name: ref.answers.get(selector) for name, ref in answers.items()}
                agreed = set(given.values())
                if len(agreed) != 1 or None in agreed:
                    continue
                if engine.answers.get(selector) != next(iter(agreed)):
                    direct.add(f"{case['name']} :: {selector}")
        outcomes = {case["name"]: grade_case(case, engines[case["name"]],
                                             {name: ref[case["name"]] for name, ref in refs.items()},
                                             requested)
                    for case in cases}
        reported = {key for name in (case["name"] for case in cases)
                    for key, _why in outcomes[name].failures}
    finally:
        shutil.rmtree(workdir, ignore_errors=True)

    missed = sorted(direct - reported)
    unexplained = [name for name in refused]
    extra = sorted(reported - direct - ledger)
    print("Mutation control — the engine is shown a page with one class renamed,")
    print("the references the page as written:")
    print(f"  {len(direct)} selector(s) where the two references agree and the engine does not:")
    print(f"      {len(direct) - len(missed)} of them are in the harness's failure list"
          + (f"; MISSED {len(missed)}: {', '.join(missed[:3])}" if missed else ""))
    if extra:
        print(f"  {len(extra)} further difference(s) reported that the control did not expect —")
        print(f"      real gaps this corpus happens to show too, e.g. {extra[0].split(' :: ')[1][:60]}")
    if unexplained:
        print(f"  {len(unexplained)} case(s) refused instead of graded: {', '.join(unexplained[:4])}")
    vacuous = len(direct) < 20
    ok = not missed and not unexplained and not vacuous
    print(f"  {'the differential notices a wrong answer, per selector and per question' if ok else 'CONTROL FAILED'}")
    if vacuous:
        print("  (the mutation moved too few answers for this corpus to prove anything;"
              " raise --count)")
    return 0 if ok else 1


# --------------------------------------------------------------------------- #


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description="the selector differential")
    parser.add_argument("--binary", default=str(REPO / "build" / "litebird"))
    parser.add_argument("--count", type=int, default=400)
    parser.add_argument("--seed", type=int, default=1)
    parser.add_argument("--size", type=int, default=0)
    parser.add_argument("--filter", default="", help="only cases whose name contains this")
    parser.add_argument("--jobs", type=int, default=2)
    parser.add_argument("--timeout", type=int, default=25)
    parser.add_argument("--show", type=int, default=14)
    parser.add_argument("--verbose", action="store_true")
    parser.add_argument("--write", action="store_true",
                        help="rewrite tests/selectors/ledger.txt from this run")
    parser.add_argument("--self-test", action="store_true")
    parser.add_argument("--mutation", action="store_true",
                        help="run only the perturbed-tree control")
    parser.add_argument("--no-self-test", action="store_true")
    parser.add_argument("--jsdom-dir", default=str(REPO / "build" / "jsdom"))
    parser.add_argument("--reference-dir", default=str(REPO / "build" / "reference"))
    parser.add_argument("--no-chromium", action="store_true")
    parser.add_argument("--no-jsdom", action="store_true")
    parser.add_argument("--keep-workdir", default="", help="write the case files here too")
    args = parser.parse_args(argv)

    if args.self_test:
        return self_test()
    if not args.no_self_test:
        controls = self_test()
        if controls:
            print("\nthe controls failed, so nothing was graded", file=sys.stderr)
            return controls
        print()

    if args.mutation:
        if not os.path.isfile(args.binary):
            print(f"diff_selectors: {args.binary} is not there", file=sys.stderr)
            return 2
        # Phase 735 raised this cap from 120. The floor of 20 was calibrated on
        # a corpus where the engine itself was wrong on about ten selectors, and
        # those wrong answers counted towards what the mutation moved; with the
        # ledger emptied, only the perturbation drives it, and 120 cases move 17
        # — below the floor, so the control failed as vacuous. The control's own
        # advice is to raise --count, and the cap is what made that advice
        # impossible to take: 240 cases move 26, of them all in the harness's
        # failure list, and the count is deterministic — the seed, the corpus
        # and both pinned references fix it.
        return mutation_control(args, gen_cases.make_cases(min(args.count, 240), args.seed,
                                                           args.size), args.reference_dir,
                                read_ledger(CORPUS / LEDGER))

    single = args.no_chromium or args.no_jsdom
    if single and not (args.no_chromium and args.no_jsdom):
        print("note: running with ONE reference. Nothing is then excluded for the references\n"
              "      disagreeing, so a case where jsdom or Blink is simply wrong reads as a\n"
              "      Litebird failure. Fine for looking; not what CI believes.", file=sys.stderr)
    if args.no_chromium and args.no_jsdom:
        print("both references are off: there is nothing to compare with", file=sys.stderr)
        return 2

    if not os.path.isfile(args.binary):
        print(f"diff_selectors: {args.binary} is not there; run `make -j4 build/litebird`",
              file=sys.stderr)
        return 2

    cases = gen_cases.make_cases(args.count, args.seed, args.size)
    if args.filter:
        cases = [case for case in cases if args.filter in case["name"]]
    if not cases:
        print("no cases match", file=sys.stderr)
        return 2
    selectors = sum(len(case["selectors"]) for case in cases)
    names = [case["name"] for case in cases]

    workdir = Path(args.keep_workdir) if args.keep_workdir else None
    holder = tempfile.TemporaryDirectory(prefix="selectors-") if workdir is None else None
    workdir = workdir or Path(holder.name)
    workdir.mkdir(parents=True, exist_ok=True)
    try:
        references: dict[str, dict[str, Answer]] = {}
        try:
            if not args.no_jsdom:
                references["jsdom"] = run_jsdom(cases, Path(args.jsdom_dir),
                                               max(1, args.jobs), args.timeout)
            if not args.no_chromium:
                references["chromium"] = run_chromium(cases, args.reference_dir, args.timeout)
        except (RuntimeError, subprocess.SubprocessError) as error:
            print(f"diff_selectors: the references did not all run: {error}\n"
                  "  an oracle with a reference it could not start is a pass by absence",
                  file=sys.stderr)
            return 2

        def engine_of(case: dict) -> tuple[str, Answer]:
            return case["name"], run_engine(args.binary, case, workdir, args.timeout)

        with concurrent.futures.ThreadPoolExecutor(max_workers=max(1, args.jobs)) as pool:
            engines = dict(pool.map(engine_of, cases))

        requested = tuple(sorted(references))
        outcomes = {case["name"]: grade_case(case, engines[case["name"]],
                                             {name: answers[case["name"]]
                                              for name, answers in references.items()},
                                             requested)
                    for case in cases}
    finally:
        if holder is not None:
            holder.cleanup()

    failures = [(key, detail) for name in names for key, detail in outcomes[name].failures]
    excluded = [(key, why) for name in names for key, why in outcomes[name].excluded]
    refused = [(key, why) for name in names for key, why in outcomes[name].refused]
    graded = sum(outcomes[name].graded for name in names)
    tally: dict[str, int] = {}
    for key, _detail in failures:
        for construct in constructs(key.split(" :: ", 1)[1] if " :: " in key else key):
            tally[construct] = tally.get(construct, 0) + 1

    path = CORPUS / LEDGER
    recorded = read_ledger(path)
    now = {key for key, _ in failures}
    new = sorted(now - recorded)
    gone = sorted(recorded - now)
    summary = (f"{graded} selectors graded over {len(cases)} cases, seed {args.seed}, "
               f"references {' + '.join(sorted(references))}")
    if args.write:
        write_ledger(path, sorted(now), summary)

    versions = []
    if not args.no_jsdom:
        versions.append(f"jsdom {JSDOM_VERSION} (nwsapi)")
    if not args.no_chromium:
        versions.append("Blink")
    print(f"Selector differential — {len(cases)} cases, {selectors} selectors asked, "
          f"against {' and '.join(versions)}")
    unparseable = [pair for pair in excluded if "no implementation can parse" in pair[1]]
    references_differ = len(excluded) - len(unparseable)
    print(f"  {graded} graded: {graded - len(failures)} agree, {len(failures)} disagree; "
          f"{len(refused)} cases refused; not graded: {references_differ} because the "
          f"references differ among themselves, {len(unparseable)} because the generator "
          f"wrote something nobody can parse"
          + ("  <-- a grammar bug, fix gen_cases.py" if unparseable else ""))
    if tally:
        print("  disagreements by construct: "
              + ", ".join(f"{name} {count}" for name, count in
                          sorted(tally.items(), key=lambda item: -item[1])[:10]))
    if args.write:
        print(f"  ledger.txt rewritten: {len(now)} line(s)")
    elif now or recorded:
        if new or gone:
            print(f"  ledger: {len(recorded)} recorded, {len(now)} this run — "
                  f"{len(new)} new, {len(gone)} fixed")
        else:
            print(f"  ledger: {len(now)} line(s) recorded, and exactly those this run")
    for key, detail in failures[:args.show]:
        print(f"  FAIL {key}\n       {detail}")
    if len(failures) > args.show:
        print(f"  ... {len(failures) - args.show} more")
    for key, why in refused[:8]:
        print(f"  REFUSED {key}: {why}")
    for key in new[:8]:
        print(f"  REGRESSION {key} — red on a run that did not record it")
    for key in gone[:8]:
        print(f"  FIXED {key} — delete it from ledger.txt, or `make diff-selectors-write`")
    if args.verbose:
        for key, why in excluded[:20]:
            print(f"  excluded {key}: {why}")
    elif excluded:
        print(f"  (the first excluded case: {excluded[0][0]}: {excluded[0][1][:140]})")
    # Recorded debt is not a red run — that is what recording it means. What
    # reddens it is a difference nobody recorded, a recorded line that has
    # started agreeing (so the file is now a floor on what is broken), and a
    # case that could not be graded at all.
    return 1 if new or gone or refused else 0


if __name__ == "__main__":
    sys.exit(main())
