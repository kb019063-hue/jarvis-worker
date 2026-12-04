#!/usr/bin/env python3
"""Selector matching, asked the same questions in three implementations.

The engine answers a CSS selector four ways — `document.querySelectorAll`,
`Element.matches`, `Element.closest`, and what its *cascade* marks with it — and
every witness this repository had for those answers, before Phase 733, was a test
someone here wrote. `tests/wpt` grades the *parsing* of grid and flexbox;
`tools/conformance/verify_svg_class_name.py` checks one `getElementsByClassName`
shape; nothing asked whether the set of elements a selector picks out is the set
the standard picks out. That is a large surface to leave ungraded: 980 lines of
matching in `src/dom/Selector.cpp`, they are on the path of every style rule in
every page, and they are the kind of code where one wrong branch is invisible
until someone reads the specification against it.

The fourth question is there because this engine has two selector
implementations, not one: `SelectorList::matches` answers for scripts and
`StyleResolver::match_selector_impl` decides what applies, and a change to either
can leave the other behind, which is a defect no test of the DOM API can see. The
cascade is asked without being told to answer: each selector gets a rule that
sets one property no other rule of the case touches, and the program reads the
property back (`gen_cases.py`'s `MARKER_POOL` says how those properties were
chosen and what had to be dropped). So `styled` is graded like any other column —
against what the two references' own cascades say — and separately from that the
engine's `matches` and `styled` are compared with *each other*, which needs no
reference at all and therefore still holds on a selector the references cannot
agree about.

The fifth question is the one a cascade is actually for, and it is asked of a
*pair*: two rules on one property, the first at `7px` and the second at `3px`, both
selecting an element the generator built them from. An element they both select
reads whichever rule the browser honours there, so the two answers — "the first
rule's marks" and "the second rule's marks" — are specificity and declaration
order, read without an API and compared like any other column. The two marks are
different lengths and neither is the base value on purpose: a rule that *lost* has
to be as visible as a rule that applied, or the report could not tell "this engine
applied a different set of rules" from "it applied the same rules and picked the
other winner", and those are two different bugs. The report says which of the two
it thinks it is, and it decides that by comparing what the cascade did with what
this engine's own `Element.matches` says the two rules should have reached — so a
pair is also answerable with no reference in sight.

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
    python3 tools/selectors/diff_selectors.py --mutation --count 240  # the perturbed-page control
    python3 tools/selectors/diff_selectors.py --count 40 --filter case-0007 --verbose
    python3 tools/selectors/diff_selectors.py --write               # refresh the ledger

Exits 0 when every graded answer agrees and when the disagreements are exactly
the ones `tests/selectors/ledger.txt` records; 1 on a new one, on a recorded one
that has healed, on a case the engine could not run, on a tree the three engines
did not build the same, on a page whose stylesheet did not apply (the `CANARY=`
line — an instrument that reads nothing grades nothing), and on a cascade that
disagrees with the script side where the differential could not reach; 2 when a
reference could not be installed or run at all — an oracle that silently ran with
one reference is worse than none.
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
FIELDS = ("hits", "matches", "closest", "styled")
# A pair's members are asked the DOM questions and not `styled`: what the cascade
# did with them is the pair's own answer, which says which of the two rules won
# where rather than only whether one of them applied.
DOM_FIELDS = ("hits", "matches", "closest")
PAIR_FIELDS = ("a", "b")                       # the first rule's marks, the second's
CANARY_OK = gen_cases.CANARY_OK                # the instrument read in this engine
CASCADE_FIELD = "styled"
# The constructs the report counts failures against, longest first so `:nth-child`
# is not counted as a bare `:`.
CONSTRUCTS = (":has(", ":is(", ":where(", ":not(", ":nth-last-", ":nth-of-type", ":nth-child",
              ":lang(", ":empty", ":only-child", ":last-child", ":first-child", ":root",
              " ~ ", " + ", " > ", "[", "#e", ":first-of-type", ":last-of-type", ",", "*")


@dataclasses.dataclass
class Answer:
    """What one implementation said about one case."""

    order: str | None = None            # the tree, before any selector was asked
    canary: str = ""                    # the instrument's own answer, `CANARY_OK` if it read
    answers: dict[str, str] = dataclasses.field(default_factory=dict)
    error: str = ""                     # why it cannot be believed, or ""
    ran: bool = True                    # False: the process did not produce output

    @property
    def usable(self) -> bool:
        return self.ran and self.order is not None

    @property
    def instrument_ok(self) -> bool:
        return self.canary == CANARY_OK


def parse_output(text: str) -> tuple[str | None, dict[str, str], str]:
    """The ORDER line and the `{selector: answers}` of a program's output.

    The engine colours what it prints to a terminal and the references do not,
    so every line is stripped here before anything is compared: without it every
    case would "differ" by exactly the escape codes, and control 6 in
    `--self-test` is the check that this function does its job.
    """
    order = None
    canary = ""
    answers: dict[str, str] = {}
    for raw in ANSI.sub("", text).splitlines():
        line = raw.rstrip()
        if line.startswith("CANARY="):
            canary = line[len("CANARY="):]
        elif line.startswith("ORDER="):
            order = line[len("ORDER="):]
        elif line.startswith("PAIR:") and " | a=" in line:
            # A pair answers for two rules at once, so it has fields of its own
            # (`a`, `b`) and not the four a selector is asked; it is kept in the
            # same map because every question about an answer is asked the same way.
            name, _, rest = line.partition(" | a=")
            answers[name] = "a=" + rest
        elif " | hits=" in line:
            # The selector is the text before the first field, and the three
            # answers keep their names, so a report can say which of them moved.
            selector, _, rest = line.partition(" | hits=")
            answers[selector] = "hits=" + rest
    return order, answers, canary


def split_fields(value: str) -> dict[str, str]:
    """`hits=…, matches=…, closest=…, styled=…` — a difference named per question.

    "The answers differ" makes a reader diff two strings by eye; "the `matches`
    answer differs, the other three agree" says the engine's `querySelectorAll` is
    right and its `matches` is not, which is a different function to go read.
    """
    out: dict[str, str] = {}
    for chunk in value.split(" | "):
        name, _, rest = chunk.partition("=")
        out[name] = rest
    return out


def field_of(answers: dict[str, Answer], selector: str, field: str) -> dict[str, str]:
    """What each of these implementations said in one column about one selector.

    A missing line or a missing column is left out rather than guessed at: the
    report then says which column was not graded, and an absent answer never
    becomes a difference.
    """
    out: dict[str, str] = {}
    for name, answer in answers.items():
        line = answer.answers.get(selector)
        if line is None:
            continue
        value = split_fields(line).get(field)
        if value is not None:
            out[name] = value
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
    order, answers, canary = parse_output(text)
    error = ""
    if done.returncode != 0:
        tail = [line for line in ANSI.sub("", done.stderr.decode("utf-8", "replace")).splitlines()
                if line.strip()]
        error = f"exited {done.returncode}" + (f": {tail[-1][:160]}" if tail else "")
    return Answer(order=order, canary=canary, answers=answers, error=error,
                  ran=bool(text.strip()))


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
            order, answers, canary = parse_output(answer.get("output") or "")
            out.append((case["name"], Answer(order=order, canary=canary, answers=answers,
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
        order, parsed, canary = parse_output(entry.get("output") or "")
        answers[name] = Answer(order=order, canary=canary, answers=parsed,
                               error=entry.get("error") or "")
    return answers


# --------------------------------------------------------------------------- #
# One case, three answers, one verdict per selector
# --------------------------------------------------------------------------- #


def id_set(line: str | None, field: str) -> set[str] | None:
    """The ids one field of one answer line names, or None when it names nothing.

    `-` is the program's word for "no elements" and becomes the empty set; a
    `THREW:` value, a missing field or a missing line is not an answer at all and
    becomes None. "The engine said nothing selected" and "the engine said nothing"
    are different facts, and a pair check that confused them would read a rule
    matching nothing as a rule that was never asked.
    """
    if line is None:
        return None
    value = split_fields(line).get(field)
    if value is None or value.startswith("THREW:"):
        return None
    return {name for name in value.split(",") if name and name != "-"}


def _names(ids: set[str]) -> str:
    return ", ".join(sorted(ids)) if ids else "nothing"


def pair_kind(mine_a: set[str] | None, mine_b: set[str] | None,
              matches_a: set[str] | None, matches_b: set[str] | None) -> str:
    """Say whether a pair that disagrees with its references applied the wrong
    rules or applied the right ones and picked the wrong winner.

    The distinction is made with *this engine's own* `Element.matches` answers and
    nothing else, so it holds whatever the references said, and it is the thing a
    reader needs first: a rule reaching an element its own matcher does not select
    is a matcher disagreement; two rules reaching the same element and the wrong
    one being honoured is a specificity or order disagreement, and the two are
    different code.

    Where the engine did not answer `matches` for a member, the kind is unknown and
    says so rather than guessing.
    """
    if mine_a is None or mine_b is None:
        return "this engine printed no pair answer to compare with"
    if matches_a is None or matches_b is None:
        return ("which of the two moved cannot be attributed: this engine did not "
                "answer `matches` for a member of the pair")
    applied, selected = mine_a | mine_b, matches_a | matches_b
    unmarked, invented = selected - applied, applied - selected
    if unmarked or invented:
        return ("a difference in what applied: this engine's own matcher selects "
                + _names(selected) + " and its cascade marked " + _names(applied)
                + (f"; selected but unmarked: {_names(unmarked)}" if unmarked else "")
                + (f"; marked but not selected: {_names(invented)}" if invented else ""))
    contested = matches_a & matches_b
    return ("a difference in which rule won: both rules applied to the elements this "
            "engine's own matcher selects, and the other rule was honoured on "
            + _names(contested) + ("" if contested else " (nothing, so the two marks "
                                   "were bound to the wrong rules)"))


@dataclasses.dataclass
class Outcome:
    """What one case came to. `graded` counts selectors, `answers` fields."""

    graded: int = 0
    answers: int = 0
    answers_by_selector: dict[str, bool] = dataclasses.field(default_factory=dict)
    failures: list[tuple[str, str]] = dataclasses.field(default_factory=list)
    excluded: list[tuple[str, str]] = dataclasses.field(default_factory=list)
    drift: list[tuple[str, str]] = dataclasses.field(default_factory=list)
    refused: list[tuple[str, str]] = dataclasses.field(default_factory=list)
    pairs_asked: int = 0                     # pairs this case put to the engines
    pairs_contested: int = 0                 # of them, ones an element sits in both halves of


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
                            f"\u2014 a parser question, so no selector answer here is graded"))
        return out

    # The cascade column is graded only against an implementation whose own
    # instrument read: the canary rules are in the same page for all three, so a
    # reference that cannot see a `<style>` rule has no styled column to be
    # believed on, and its other three answers are still wanted. Losing the
    # instrument is not a Litebird failure, and it is not a licence to grade
    # `styled` against nothing either \u2014 the field is dropped, named, and counted.
    if not engine.instrument_ok:
        out.refused.append((case["name"],
                            f"the cascade instrument did not read here: CANARY="
                            f"{engine.canary or 'absent'} \u2014 the tree and the three DOM answers "
                            f"are not graded on a page whose stylesheet was not applied"))
        return out
    # Two, or none. One implementation's cascade, however well its instrument
    # read, is an opinion about what a selector matches, and this lane grades
    # nothing on an opinion: the same rule that refuses to run with one reference
    # refuses to run the cascade column with one cascade.
    clean = [name for name, answer in usable.items() if answer.instrument_ok]
    cascade_refs = usable if len(clean) == len(usable) else {}
    broken = [f"{name} ({usable[name].canary or 'absent'})" for name in usable
              if not usable[name].instrument_ok]
    if broken:
        out.excluded.append((case["name"],
                             "the cascade instrument did not read in "
                             + ", ".join(broken) + ": the styled field is not graded there"))

    for selector in selectors:
        key = f"{case['name']} :: {selector}"
        probe = next(iter(usable.values())).answers.get(selector)
        if probe is not None and all(value.startswith("THREW:")
                                    for value in split_fields(probe).values()):
            # Every implementation rejects it, which is a fact about my grammar and
            # not about anybody: counting it as agreement would let an unsupported
            # construct hide inside the pass total.
            out.excluded.append((key, "no implementation can parse it, so it grades nothing: "
                                 + probe[:80]))
            continue
        engine_line = engine.answers.get(selector)
        if engine_line is None:
            out.graded += 1
            out.failures.append((key, "the engine printed nothing for it"
                                 + (f" ({engine.error})" if engine.error else "")))
            continue
        want = split_fields(engine_line)          # the engine's own four answers
        differs: list[str] = []
        for field in FIELDS:
            sources = cascade_refs if field == CASCADE_FIELD else usable
            values = field_of(sources, selector, field)
            if not values:
                out.excluded.append((key, f"no reference answered the {field} field"))
                continue
            if len(set(values.values())) > 1:
                out.excluded.append((key, f"the references differ among themselves on the "
                                     f"{field} field ("
                                     + "; ".join(f"{n}={v[:36]}" for n, v in values.items())
                                     + ")"))
                continue
            expected = next(iter(values.values()))
            if not out.answers_by_selector.get(selector):
                out.graded += 1
            out.answers_by_selector[selector] = True
            out.answers += 1
            got = want.get(field)
            if got == expected:
                continue
            differs.append(f"the {field} answer is {got!r}, the references say {expected!r}")
        if differs:
            out.failures.append((key, "; ".join(differs)))
        # The reference-free half: this engine's two selector implementations
        # must not disagree about the same page, whatever the references say.
        # `matches` answers with the DOM matcher and `styled` with the cascade's,
        # both over the same walk in the same order, so the two strings must be
        # equal \u2014 and they are compared here rather than only where a reference
        # happens to be usable, which is the point: a construct nwsapi and Blink
        # disagree about is excluded from the differential and still graded here.
        mine = split_fields(engine_line)
        dom, casc = mine.get("matches"), mine.get(CASCADE_FIELD)
        if (dom is not None and casc is not None and dom != casc
                and not any(v.startswith("THREW:") for v in (dom, casc))):
            out.drift.append((key, f"this engine's cascade marks {casc!r} where its "
                                   f"Element.matches says {dom!r} \u2014 the same selector, the same "
                                   f"page, two matcher implementations "
                                   f"(`SelectorList::matches`, `StyleResolver::match_selector_impl`)"))
    for index, pair in enumerate(case.get("pairs", [])):
        key = f"{case['name']} :: {pair['a']} + {pair['b']}"
        out.pairs_asked += 1
        # The members are asked the three DOM questions, graded like any selector:
        # they are selectors, and the pair asks nothing of them that the DOM does
        # not. What they are not asked is `styled` — the pair's own line answers
        # for that, and answers it better, since it says which of the two rules won
        # where instead of only whether one of them applied.
        for member in (pair["a"], pair["b"]):
            member_key = f"{case['name']} :: {member}"
            probe = next(iter(usable.values())).answers.get(member)
            if probe is not None and all(value.startswith("THREW:")
                                        for value in split_fields(probe).values()):
                out.excluded.append((member_key, "no implementation can parse it, so "
                                     "it grades nothing: " + probe[:80]))
                continue
            engine_line = engine.answers.get(member)
            if engine_line is None:
                out.graded += 1
                out.failures.append((member_key, "the engine printed nothing for it"
                                     + (f" ({engine.error})" if engine.error else "")))
                continue
            differs = []
            for field in DOM_FIELDS:
                values = field_of(usable, member, field)
                if not values:
                    out.excluded.append((member_key, f"no reference answered the {field} field"))
                    continue
                if len(set(values.values())) > 1:
                    out.excluded.append((member_key, f"the references differ among "
                                         f"themselves on the {field} field ("
                                         + "; ".join(f"{n}={v[:36]}" for n, v in values.items())
                                         + ")"))
                    continue
                expected = next(iter(values.values()))
                if not out.answers_by_selector.get(member):
                    out.graded += 1
                out.answers_by_selector[member] = True
                out.answers += 1
                got = split_fields(engine_line).get(field)
                if got != expected:
                    differs.append(f"the {field} answer is {got!r}, the references say {expected!r}")
            if differs:
                out.failures.append((member_key, "; ".join(differs)))

        # The pair itself: two fields, the first rule's marks and the second's.
        # Graded only against cascades whose own instrument read, by the same "two
        # cascades or none" policy the `styled` column is graded by.
        line = engine.answers.get(f"PAIR:{index}")
        graded_fields = 0
        differs = []
        for field in PAIR_FIELDS:
            values = field_of(cascade_refs, f"PAIR:{index}", field)
            if not values:
                out.excluded.append((key, f"no reference answered the {field} field of the pair"))
                continue
            if len(set(values.values())) > 1:
                out.excluded.append((key, f"the references differ among themselves on the "
                                     f"pair's {field} answer ("
                                     + "; ".join(f"{n}={v[:36]}" for n, v in values.items())
                                     + ")"))
                continue
            expected = next(iter(values.values()))
            graded_fields += 1
            out.answers += 1
            got = split_fields(line or "").get(field)
            if got != expected:
                differs.append(f"the {field} answer is {got!r}, the references say {expected!r}")
        if graded_fields:
            out.graded += 1
        if line is None:
            out.graded += not graded_fields
            out.failures.append((key, "the engine printed no pair answer for it"))
        elif differs:
            mine_a = id_set(line, "a")
            mine_b = id_set(line, "b")
            out.failures.append((key, "; ".join(differs) + " — " + pair_kind(
                mine_a, mine_b, id_set(engine.answers.get(pair["a"]), "matches"),
                id_set(engine.answers.get(pair["b"]), "matches"))))

        # Is there an element both rules reach? A fact about the page, taken from a
        # reference that answered, and reported beside the count of pairs so that a
        # run which asked 800 questions about pairs nobody contested is visible as
        # such instead of reading as coverage.
        for answer in usable.values():
            left = id_set(answer.answers.get(pair["a"]), "matches")
            right = id_set(answer.answers.get(pair["b"]), "matches")
            if left is not None and right is not None:
                out.pairs_contested += bool(left & right)
                break

        # The reference-free half of the pair question, as the `styled` column has
        # one: whatever the references say, this engine's cascade and this engine's
        # own matcher must tell the same story about the same two rules. A pair
        # that marks an element its own matcher does not select is a contradiction
        # nobody has to be asked about — and it cannot see a wrong *winner*, since
        # both marks still land on elements both matchers accept. That is the half
        # the references are needed for, and the mutation control keeps the two
        # apart on purpose.
        ma = id_set(engine.answers.get(pair["a"]), "matches")
        mb = id_set(engine.answers.get(pair["b"]), "matches")
        mine_a = id_set(line, "a") if line is not None else None
        mine_b = id_set(line, "b") if line is not None else None
        if ma is not None and mb is not None and mine_a is not None and mine_b is not None:
            applied, selected = mine_a | mine_b, ma | mb
            if (applied != selected or mine_a - ma or mine_b - mb):
                out.drift.append((key,
                                  f"the cascade marks {_names(applied)} with two rules this "
                                  f"engine's own `Element.matches` says select {_names(selected)} "
                                  f"— the same page, two matcher implementations"))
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
    """`make diff-selectors-write`, and nothing else, touches this file.

    A pair's line names both of its rules, because a pair is one question and half
    of it is not an answer. Cascade drift is not written here even when it is what
    made the run red. A
    ledger line means "this engine answers differently from two that agree", and
    a self-contradiction is not that: there is no third opinion to catch it up
    to, so recording it would only teach the check to tolerate it.
    """
    header = [
        "# The selector answers this engine gives that its two references, agreeing",
        "# with each other, do not. One `case :: selector` per line, and `case :: A + B`",
        "# for a pair of rules on one property that share an element. A debt, not a",
        "# scoreboard: it may only fall; a line whose answer has started agreeing",
        "# fails the run until it is deleted, and a disagreement that is not here",
        "# fails as a REGRESSION. `make diff-selectors-write` writes it from a run,",
        "# and nothing else.",
        f"# Last written: {summary}.",
    ]
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text("\n".join(header) + "\n" + "\n".join(sorted(keys)) + "\n",
                    encoding="utf-8")


def drift_that_stands_alone(drift: list[tuple[str, str]],
                            failures: list[tuple[str, str]]) -> list[tuple[str, str]]:
    """The drift the differential did not already name.

    A cascade that disagrees with the script side is, whenever the references
    could be asked about that selector, also a differential failure — so
    counting it twice would only train a reader to ignore the line. What is left
    is the half nothing else sees: a selector the references could not grade, or
    could not grade in that column, where the engine's two matchers still owed
    each other an answer and gave two. That is what this returns, and what the
    run is red about.
    """
    caught = {key for key, _why in failures}
    return [pair for pair in drift if pair[0] not in caught]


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
    """Eighteen judgements about made-up answers, whose right answers are known.

    Nothing here needs an engine: the controls are about the comparing, because
    the failure a differential oracle can have that no other kind can is to
    grade nothing and report it as agreement. The one that dies first if
    `--no-jsdom`/`--no-self-test` ever quietly runs with one reference is control
    10; the one that dies if an unanswerable selector starts being counted as a
    pass is control 7; the three that exist for the cascade column are 11 to 13,
    and they are the reason it was worth adding — a column graded against nothing,
    or a `styled` difference smoothed into "the references disagree", would each
    have looked like a lane that merely found no bugs.
    """
    case = {"name": "case-0001", "selectors": ["div .a", "p > span", "x:y(z)", "a.b"],
            "pairs": [], "html": "", "code": "", "ids": []}
    # Every answer carries four columns. `styled` repeats what `matches` said,
    # because both are the same walk over the same elements in the same order and
    # a fabricated disagreement between them would make every control about drift.
    engine_ok = Answer(
        order="e1,e2", canary=CANARY_OK,
        answers={"div .a": "hits=e1 | matches=e1 | closest=e1 | styled=e1",
                 "p > span": "hits=e2 | matches=- | closest=e2 | styled=-",
                 # A selector no implementation accepts: it grades nothing, and
                 # saying "agree" about four SyntaxErrors would be a lie.
                 "x:y(z)": "hits=THREW:SyntaxError | matches=THREW:SyntaxError"
                           " | closest=THREW:SyntaxError | styled=THREW:SyntaxError",
                 "a.b": "hits=- | matches=- | closest=-,- | styled=-"})

    def ref(**over):
        return Answer(order=over.get("order", "e1,e2"), canary=over.get("canary", CANARY_OK),
                      answers={**engine_ok.answers, **over.get("answers", {})},
                      error=over.get("error", ""), ran=over.get("ran", True))

    checks: list[tuple[str, bool]] = []
    BOTH = ("chromium", "jsdom")

    def check(name: str, ok: bool) -> None:
        checks.append((name, ok))

    # 1. three agree, and the unparseable one is not counted among them
    one = grade_case(case, engine_ok, {"jsdom": ref(), "chromium": ref()}, BOTH)
    check("agreement grades as agreement, and nothing-parseable is not graded",
          one.graded == 3 and one.answers == 12 and not one.failures
          and any("no implementation can parse it" in why for _k, why in one.excluded))
    # 2. one id differs in one field of one selector
    bad = Answer(order="e1,e2", canary=CANARY_OK,
                 answers={**engine_ok.answers,
                          "div .a": "hits=e1,e2 | matches=e1 | closest=e1 | styled=e1"})
    two = grade_case(case, bad, {"jsdom": ref(), "chromium": ref()}, BOTH)
    check("one extra id in one answer is a failure",
          len(two.failures) == 1 and "the hits answer is" in two.failures[0][1]
          and "matches" not in two.failures[0][1])
    # 3. the references differ among themselves → excluded, and not graded
    three = grade_case(case, bad, {"jsdom": ref(),
                                   "chromium": ref(answers={"div .a": "hits=e2 | matches=e1"
                                                            " | closest=e1 | styled=e1"})}, BOTH)
    check("a difference between the references is not a verdict",
          not three.failures and any("differ among themselves on the hits field" in why
                                     for _k, why in three.excluded)
          and three.graded == 3 and three.answers == 11)
    # 4. the engine said nothing at all
    four = grade_case(case, Answer(ran=False, error="exited 70"),
                      {"jsdom": ref(), "chromium": ref()}, BOTH)
    check("a refusal is not a pass", not four.graded and not four.failures and len(four.refused) == 1)
    # 5. no reference answered at all
    five = grade_case(case, engine_ok, {"jsdom": Answer(ran=False), "chromium": Answer(ran=False)},
                      BOTH)
    check("no reference at all refuses the case instead of passing it",
          not five.graded and not five.failures and len(five.refused) == 1)
    # 6. the colours the engine prints with are not part of the answer
    coloured = "\n".join(
        f"\x1b[1;32m{line}\x1b[0m" for line in
        ["ORDER=e1,e2", f"CANARY={CANARY_OK}"]
        + [f"{sel} | {val}" for sel, val in engine_ok.answers.items()])
    order, answers, canary = parse_output(coloured)
    check("an ANSI-painted answer equals a plain one",
          order == "e1,e2" and canary == CANARY_OK and answers == engine_ok.answers)
    # 7. the engine stopped half way through: the rest is a failure, not a pass
    half = Answer(order="e1,e2", canary=CANARY_OK, answers={"div .a": engine_ok.answers["div .a"]})
    seven = grade_case(case, half, {"jsdom": ref(), "chromium": ref()}, BOTH)
    check("a selector the engine never answered is a failure",
          len(seven.failures) == 2 and all("printed nothing" in why for _k, why in seven.failures)
          and any("x:y(z)" in key for key, _why in seven.excluded))
    # 8. a different tree is refused, and no selector is graded on top of it
    eight = grade_case(case, Answer(order="e1", canary=CANARY_OK, answers=engine_ok.answers),
                       {"jsdom": ref(), "chromium": ref()}, BOTH)
    check("a case whose tree differs is refused, not graded",
          not eight.graded and not eight.failures and any("tree itself differs" in why
                                                          for _k, why in eight.refused))
    # 9. the same seed and number give the same case, in five tags only
    a = gen_cases.make_case(7, 3)
    b = gen_cases.make_case(7, 3)
    tree = a["html"][a["html"].index("<body>"):]      # the sheet is not the tree
    tags = set(re.findall(r"<(\w+)", tree))           # opening tags only
    check("the same seed and number give the same case, in five tags only",
          a == b and tags == {"body", *gen_cases.TAGS})
    # 10. a reference that went quiet is refused, not dropped: this is the check
    # that the oracle cannot be narrowed to one implementation by an install that
    # failed.
    ten = grade_case(case, engine_ok, {"jsdom": ref()}, BOTH)
    check("a reference that did not answer is refused, not graded alone",
          not ten.graded and len(ten.refused) == 1 and "did not answer" in ten.refused[0][1])
    # 11. a difference only the cascade can see
    cascade_only = Answer(order="e1,e2", canary=CANARY_OK,
                          answers={**engine_ok.answers,
                                   "div .a": "hits=e1 | matches=e1 | closest=e1 | styled=-"})
    eleven = grade_case(case, cascade_only, {"jsdom": ref(), "chromium": ref()}, BOTH)
    check("a cascade-only difference is reported, and says so",
          len(eleven.failures) == 1 and "the styled answer is" in eleven.failures[0][1]
          and "hits" not in eleven.failures[0][1]
          and any("cascade marks" in why for _k, why in eleven.drift))
    # 12. one reference's instrument did not read: the styled field goes, the
    # selector stays, because the other three answers are still two witnesses.
    twelve = grade_case(case, engine_ok,
                        {"jsdom": ref(), "chromium": ref(canary="pos-miss,neg-ok")}, BOTH)
    check("a broken instrument costs one field and not the selector",
          twelve.graded == 3 and twelve.answers == 9 and not twelve.failures
          and any("styled field is not graded" in why for _k, why in twelve.excluded))
    # 13. drift where no reference could have said: the selector is excluded from
    # the differential, and the engine is still answerable for its two matchers.
    both_drift = Answer(order="e1,e2", canary=CANARY_OK,
                        answers={**engine_ok.answers,
                                 "p > span": "hits=e2 | matches=e2 | closest=e2 | styled=-"})
    thirteen = grade_case(case, both_drift,
                          {"jsdom": ref(answers={"p > span": "hits=e2 | matches=e2 | closest=e2"
                                                 " | styled=e2"}),
                           "chromium": ref(answers={"p > span": "hits=e2 | matches=e2 | closest=e2"
                                                     " | styled=-"})}, BOTH)
    check("the engine's two matchers are answerable even when the references are not",
          any("p > span" in key and "cascade marks" in why for key, why in thirteen.drift)
          and not [1 for key, _w in thirteen.failures if "p > span" in key]
          and any("on the styled field" in why for key, why in thirteen.excluded
                  if "p > span" in key))

    # 14. the policy above, on lists this control makes up: a cascade difference
    # the differential already failed is context, one it could not reach is not.
    fourteen = drift_that_stands_alone([("k1", "a"), ("k2", "b")], [("k1", "already failed")])
    check("drift already named by the differential is not counted twice, and the rest is",
          [key for key, _why in fourteen] == ["k2"])

    # 15. a pair, agreed by everybody: the second rule won the element both rules
    # select, and that is graded as agreement rather than read as silence.
    pair_case = {"name": "case-0002", "selectors": [],
                 "pairs": [{"a": ".x", "b": ".y", "prop": "margin-right",
                            "shape": "two-classes", "tie": True}],
                 "html": "", "code": "", "ids": []}
    pair_answers = {".x": "hits=e1,e2 | matches=e1,e2 | closest=e1",
                    ".y": "hits=e2,e3 | matches=e2,e3 | closest=e3",
                    "PAIR:0": "a=e1 | b=e2,e3"}

    def pair_engine(**over):
        return Answer(order="e1,e2,e3", canary=CANARY_OK,
                      answers={**pair_answers, **over.get("answers", {})})

    fifteen = grade_case(pair_case, pair_engine(),
                         {"jsdom": pair_engine(), "chromium": pair_engine()}, BOTH)
    check("a pair both references and this engine agree about is graded, and knows it was contested",
          not fifteen.failures and fifteen.pairs_asked == 1 and fifteen.pairs_contested == 1
          and fifteen.answers == 8 and fifteen.graded == 3)
    # 16. both rules applied to the same elements and the wrong one was honoured:
    # the failure has to say which of the two, not only that something moved.
    sixteen = grade_case(pair_case, pair_engine(
        answers={"PAIR:0": "a=e1,e2 | b=e3"}),
        {"jsdom": pair_engine(), "chromium": pair_engine()}, BOTH)
    check("a wrong winner is named as a winner, and as a field of the pair",
          len(sixteen.failures) == 1 and "the a answer" in sixteen.failures[0][1]
          and "which rule won" in sixteen.failures[0][1]
          and sixteen.failures[0][0].endswith(".x + .y"))
    # 17. the rules reached the wrong elements at all: same pair, other verdict.
    seventeen = grade_case(pair_case, pair_engine(
        answers={"PAIR:0": "a=e1 | b=-"}),
        {"jsdom": pair_engine(), "chromium": pair_engine()}, BOTH)
    check("a pair that applied to the wrong elements is told apart from a wrong winner",
          len(seventeen.failures) == 1 and "what applied" in seventeen.failures[0][1]
          and "which rule won" not in seventeen.failures[0][1])
    # 18. a pair the references cannot agree about is excluded from grading, and
    # this engine's own two matchers are still answerable for it.
    eighteen = grade_case(pair_case, pair_engine(
        answers={"PAIR:0": "a=e1,e9 | b=e2,e3"}),
        {"jsdom": pair_engine(answers={"PAIR:0": "a=e1 | b=e2,e3"}),
         "chromium": pair_engine(answers={"PAIR:0": "a=e2 | b=e1,e3"})}, BOTH)
    check("a pair the references disagree about is excluded, and the engine's own two matchers still answer",
          any("pair's a answer" in why for _k, why in eighteen.excluded)
          and any("case-0002 :: .x + .y" == key and "cascade marks" in why
                  for key, why in eighteen.drift)
          and not eighteen.failures)

    width = max(len(name) for name, _ in checks)
    failed = 0
    print("Controls (made-up answers, right answers known by construction):")
    for name, ok in checks:
        print(f"  {name:<{width}}  {'ok' if ok else 'FAIL'}")
        failed += 0 if ok else 1
    print(f"  {len(checks) - failed}/{len(checks)} controls pass")
    return 1 if failed else 0


def mutation_control(args, cases: list[dict], references_dir: str, ledger: set[str]) -> int:
    """Prove the differential catches a wrong answer from a real engine.

    The engine is handed a page in which the class `alpha` has been renamed,
    while the two references get the page as generated. So every answer the
    engine gives for a selector touching `.alpha` is now the answer for a tree
    that is not the one the references describe — a wrong answer of a kind and
    volume no hand-written case could fake, and the ids and their order are
    untouched, so the case is still graded: a differential that noticed the
    perturbation only through the ORDER line would have caught the wrong thing.

    A second perturbation rides along, and it is the one the cascade column
    exists for: the first marker rule of each page is retargeted at a class the
    tree does not have, so the engine's own stylesheet ends up saying something
    its `Element.matches` does not. Nothing about the tree moves, so no
    comparison of the two references and nothing else in the lane would have
    noticed it — it is visible in the `styled` column and nowhere else, which is
    why the control requires it there, by name.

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
    def sabotaged_html(case: dict) -> str:
        """The page the control hands the engine: a renamed class, and one pair reordered.

        The class rename is the perturbation no hand-written case could fake: every
        answer about a selector touching `.alpha` becomes the answer for a tree the
        references were not describing, while the ids and their order are untouched,
        so the case is still graded.

        The second perturbation is the one the pair column exists for, and it is a
        reordering rather than a re-marking on purpose. The two rules of a *tie* pair
        exchange places in the sheet: each rule keeps its own mark, so every element
        only one of them selects still reads the mark of the rule that selects it,
        the union of marked elements is untouched, and this engine's own `matches`
        still tells the same story \u2014 only the element they both select moves from
        one mark to the other. A swap of the marks instead would move the uncontested
        elements too, the reference-free drift check would catch that, and the control
        would prove the wrong witness.
        """
        html = case["html"].replace("alpha", "alphb")
        for pair in case.get("pairs", []):
            if not pair["tie"] or "alpha" in pair["a"] or "alpha" in pair["b"]:
                continue
            first = f'{pair["a"]} {{ {pair["prop"]}: {gen_cases.MARK} }}'
            second = f'{pair["b"]} {{ {pair["prop"]}: {gen_cases.MARK_OTHER} }}'
            lines = html.split("\n")
            if first not in lines or second not in lines:
                continue
            before, after = lines.index(first), lines.index(second)
            lines[before], lines[after] = lines[after], lines[before]
            return "\n".join(lines)
        return html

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
            moved["html"] = sabotaged_html(case)
            return case["name"], run_engine(args.binary, moved, workdir, args.timeout)

        with concurrent.futures.ThreadPoolExecutor(max_workers=max(1, args.jobs)) as pool:
            engines = dict(pool.map(engine_of, cases))

        direct: set[str] = set()
        pair_only: set[str] = set()
        resolution_only: set[str] = set()
        planted = 0
        pages_with_a_swap = 0
        refused: list[str] = []
        for case in cases:
            answers = {name: ref[case["name"]] for name, ref in refs.items()}
            orders = {name: ref.order for name, ref in answers.items()}
            if len(set(orders.values())) > 1 or engines[case["name"]].order != next(iter(orders.values())):
                refused.append(case["name"])
                continue
            engine = engines[case["name"]]
            if engine.instrument_ok and engine.answers:
                planted += sabotaged_html(case) != case["html"]
            pages_with_a_swap += sabotaged_html(case) != case["html"].replace("alpha", "alphb")

            def agreed(key: str) -> str | None:
                """What both references answered for one line, or None if they differ."""
                given = {name: ref.answers.get(key) for name, ref in answers.items()}
                return next(iter(given.values())) if len(set(given.values())) == 1 else None

            asked = list(case["selectors"])
            asked += [member for pair in case.get("pairs", []) for member in (pair["a"], pair["b"])]
            for key_name in asked:
                want = agreed(key_name)
                if want is None:
                    continue
                if engine.answers.get(key_name) != want:
                    direct.add(f"{case['name']} :: {key_name}")
            for index, pair in enumerate(case.get("pairs", [])):
                key = f"{case['name']} :: {pair['a']} + {pair['b']}"
                want = agreed(f"PAIR:{index}")
                got = engine.answers.get(f"PAIR:{index}")
                if want is None or got is None or got == want:
                    continue
                direct.add(key)
                # The pair column alone: both rules' own DOM answers are what the
                # references said, so nothing but the cascade moved.
                if (engine.answers.get(pair["a"]) == agreed(pair["a"])
                        and engine.answers.get(pair["b"]) == agreed(pair["b"])):
                    pair_only.add(key)
                    want_a, want_b = id_set(want, "a") or set(), id_set(want, "b") or set()
                    got_a, got_b = id_set(got, "a") or set(), id_set(got, "b") or set()
                    if want_a | want_b == got_a | got_b:
                        resolution_only.add(key)
        outcomes = {case["name"]: grade_case(case, engines[case["name"]],
                                             {name: ref[case["name"]] for name, ref in refs.items()},
                                             requested)
                    for case in cases}
        details = {key: why for name in outcomes for key, why in outcomes[name].failures}
        reported = set(details)
        drift_keys = {key for name in outcomes for key, _why in outcomes[name].drift}
    finally:
        shutil.rmtree(workdir, ignore_errors=True)

    missed = sorted(direct - reported)
    missed_cascade = sorted(pair_only - reported)
    named = sorted(key for key in pair_only
                   if "the a answer" in details.get(key, "") or "the b answer" in details.get(key, ""))
    called = sorted(key for key in resolution_only if "which rule won" in details.get(key, ""))
    mislaid = sorted(key for key in resolution_only if "what applied" in details.get(key, ""))
    also_drift = sorted(resolution_only & drift_keys)
    unexplained = list(refused)
    extra = sorted(reported - direct - ledger)
    print("Mutation control \u2014 the engine is shown a page with one class renamed, and")
    print("with the two rules of one tie pair exchanged; the references the page as written:")
    print(f"  {len(direct)} answer(s) where the two references agree and the engine does not:")
    print(f"      {len(direct) - len(missed)} of them are in the harness's failure list"
          + (f"; MISSED {len(missed)}: {', '.join(missed[:3])}" if missed else ""))
    print(f"  {len(pair_only)} pair(s) only the pair column can see, of {pages_with_a_swap} "
          "page(s) whose pair was reordered:")
    print(f"      {len(pair_only) - len(missed_cascade)} reported, and named as `a`/`b` in "
          f"{len(named)}")
    if missed_cascade:
        print(f"      MISSED {len(missed_cascade)}: {', '.join(missed_cascade[:3])}")
    print(f"  {len(resolution_only)} of those with the union of marked elements unchanged \u2014 "
          "a difference in which rule won:")
    print(f"      {len(called)} called a wrong winner, {len(mislaid)} mislaid as an "
          "applied-set difference")
    print(f"      the reference-free drift check named {len(also_drift)} of them, and must name "
          "none: both rules still reach elements this engine's own matcher selects, so only "
          "a reference can say the wrong one was honoured")
    if extra:
        print(f"  {len(extra)} further difference(s) reported that the control did not expect \u2014")
        print(f"      real gaps this corpus happens to show too, e.g. {extra[0].split(' :: ')[1][:60]}")
    if unexplained:
        print(f"  {len(unexplained)} case(s) refused instead of graded: {', '.join(unexplained[:4])}")
    vacuous = len(direct) < 20 or len(resolution_only) < 20
    ok = (not missed and not unexplained and not vacuous and not missed_cascade
          and len(named) == len(pair_only) and len(called) == len(resolution_only)
          and not mislaid and not also_drift)
    print(f"  {'the differential notices a wrong answer, per selector, per pair, and per question' if ok else 'CONTROL FAILED'}")
    if vacuous:
        print("  (the mutation moved too few answers \u2014 "
              f"{len(direct)} in total, {len(resolution_only)} pure winner differences, "
              "against a floor of 20 \u2014 for this corpus to prove anything; raise --count)")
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
    pair_count = sum(len(case.get("pairs", [])) for case in cases)
    names = [case["name"] for case in cases]
    # Which properties the run actually asks about. A property in the pool that
    # no rule carries is a property this differential does not test, and until
    # Phase 781 it could be silently unreachable: a case has at most twelve
    # selectors, so a pool taken in order left every later member undrawn. The
    # count is printed with the run's own numbers, and a pool member that never
    # appears refuses the run: a lane cannot report agreement about a property
    # it never asked for.
    census = {name: 0 for name in gen_cases.MARKER_POOL}
    for case in cases:
        for marked in case.get("marks", ()):
            census[marked] = census.get(marked, 0) + 1
    undrawn = [name for name, drawn in census.items() if not drawn]
    if undrawn and not args.filter:
        print("diff_selectors: the pool holds properties no rule carries: "
              + ", ".join(undrawn) + "\n  a mark nothing draws is a property this run does "
              "not ask about; fix gen_cases.py", file=sys.stderr)
        return 2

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
    drift = [(key, why) for name in names for key, why in outcomes[name].drift]
    graded = sum(outcomes[name].graded for name in names)
    answered = sum(outcomes[name].answers for name in names)
    blocking_drift = drift_that_stands_alone(drift, failures)
    tally: dict[str, int] = {}
    for key, _detail in failures:
        for construct in constructs(key.split(" :: ", 1)[1] if " :: " in key else key):
            tally[construct] = tally.get(construct, 0) + 1

    path = CORPUS / LEDGER
    recorded = read_ledger(path)
    now = {key for key, _ in failures}
    new = sorted(now - recorded)
    gone = sorted(recorded - now)
    summary = (f"{answered} answers over {graded} questions and {len(cases)} cases, seed "
               f"{args.seed}, references {' + '.join(sorted(references))}")
    if args.write:
        write_ledger(path, sorted(now), summary)

    versions = []
    if not args.no_jsdom:
        versions.append(f"jsdom {JSDOM_VERSION} (nwsapi)")
    if not args.no_chromium:
        versions.append("Blink")
    print(f"Selector differential — {len(cases)} cases, {selectors} selectors and "
          f"{pair_count} pairs asked, against {' and '.join(versions)}")
    unparseable = [pair for pair in excluded if "no implementation can parse" in pair[1]]
    references_differ = len(excluded) - len(unparseable)
    print(f"  {graded} questions ({selectors} selectors, {pair_count * 2} pair members, "
          f"{pair_count} pairs), {answered} answers: {graded - len(failures)} agree, "
          f"{len(failures)} disagree; {len(refused)} cases refused; not graded: "
          f"{references_differ} because the references differ among themselves, "
          f"{len(unparseable)} because the generator wrote something nobody can parse"
          + ("  <-- a grammar bug, fix gen_cases.py" if unparseable else ""))
    pairs_asked = sum(outcomes[name].pairs_asked for name in names)
    pairs_contested = sum(outcomes[name].pairs_contested for name in names)
    pair_keys = {f"{case['name']} :: {pair['a']} + {pair['b']}"
                 for case in cases for pair in case.get("pairs", [])}
    pair_failures = [pair for pair in failures if pair[0] in pair_keys]
    if pairs_asked:
        print(f"  pairs: {pairs_asked} asked, {pairs_contested} of them with an element both "
              f"rules selected; {len(pair_failures)} disagree about which rule won")
    drawn = [count for count in census.values() if count]
    if drawn:
        # "none left out" is a claim about the run, not about the pool: a
        # filtered run asks the properties its cases happen to carry, and says so
        # rather than borrowing the unfiltered run's line.
        left_out = len(census) - len(drawn)
        print(f"  marks: {len(drawn)} pooled properties, each drawn {min(drawn)} to {max(drawn)} "
              f"times over the run"
              + ("; the cases asked none of the other " + str(left_out) if left_out else ", none left out"))
    print(f"  cascade drift (this engine's two matchers, one page): {len(drift)} selector(s), "
          f"{len(blocking_drift)} of them on a selector the references could not grade")
    if drift and not blocking_drift:
        print("      every one of them is also a disagreement above, so this line adds nothing")
    elif blocking_drift:
        print("      these are the failures: nothing else in the lane, and no reference, could see them")
    else:
        print("      the cascade and the script side answer the same, on every selector asked")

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
    for key, why in blocking_drift[:args.show]:
        print(f"  DRIFT {key}\n       {why}")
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
    # case that could not be graded at all, and a cascade that disagrees with the
    # script side of the same engine where no reference could have said so.
    return 1 if new or gone or refused or blocking_drift else 0


if __name__ == "__main__":
    sys.exit(main())
