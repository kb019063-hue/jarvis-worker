"""Grading, the ledger and the report: the half this repository's two CSS
differentials share.

`tools/computed/diff_computed.py` asks what a declaration *computes to*;
`tools/computed/style_api.py` asks what the `CSSStyleDeclaration` a script writes
with does with it. Both hand one page and one program to this engine and to
jsdom's cssstyle and Blink, both grade a question only where those two agree, and
both keep a ledger of the answers that stand. That half is here — one copy, so a
change to what "the two agree" means cannot be made in one lane and forgotten in
the other.

    from grading import Tally, grade, report, read_ledger, write_ledger

Nothing in this file runs an engine: the runners are `tools/selectors/`, which
owns the pinned versions and the two drivers, and a caller passes it the answers.
"""

from __future__ import annotations

import sys
from pathlib import Path

REPO = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "selectors"))

import diff_selectors as reference          # noqa: E402  (the two references, and the engine)

#: `(element, property, expected)` for the one declaration every implementation
#: must read, and the element nobody declared anything about.
Canary = tuple[tuple[str, str, str], ...]


class Tally:
    """What one run found, and every answer it is allowed to say it about."""

    def __init__(self) -> None:
        self.graded = 0
        self.excluded: list[tuple[str, str, str, str]] = []       # key, jsdom, chromium, doc
        self.disagreements: list[tuple[str, str, str, str]] = []  # key, refs, engine, doc
        self.unanswered: list[str] = []                            # the engine said nothing
        self.refusals: list[str] = []                              # an instrument broke
        self.cases = 0

    @property
    def keys(self) -> list[str]:
        return [key for key, _, _, _ in self.disagreements]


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


def grade(cases: list[dict], engine: dict, jsdom: dict, chromium: dict, tally: Tally,
          canary: Canary) -> Tally:
    """Compare the three, question by question, and refuse a case that is broken.

    A case is refused when an instrument cannot answer a question it was asked: a
    missing answer is not a disagreement, and grading one as if it were a value
    would blame the engine for the harness. The canaries are refused the same way.
    """
    for case in cases:
        label = case["name"]
        tally.cases += 1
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
        # simplest thing on the page, nothing else on it is worth asking.
        for who, answer in tables.items():
            for element, prop, wanted in canary:
                got = field(answer, f"{element}:{prop}")
                if got != wanted:
                    tally.refusals.append(f"{label}: {who} reads {element}:{prop}"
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


def vacuous(cases: list[dict], engine: dict, jsdom: dict, chromium: dict,
            exempt: tuple[str, ...] = ()) -> list[str]:
    """The answers that are the same error in all three implementations.

    A question whose body throws everywhere measures nothing: three
    implementations answering `!ReferenceError` agree, the ledger stays empty, and
    the lane reports a clean bill of health for a question it never asked. That is
    how Phase 881's corpus hid a helper that named an undefined variable — the
    mutation control caught it, because no perturbation could move an answer that
    was the same exception on both pages.

    A question that *is* about a throw is exempt by name (`exempt`), and so is any
    key the corpus marks as an error question: the answer is then the name of the
    error, which is what the question asked.
    """
    found: list[str] = []
    for case in cases:
        name = case["name"]
        lines = {impl: table.get(name) for impl, table in
                 (("engine", engine), ("jsdom", jsdom), ("chromium", chromium))}
        if any(answer is None for answer in lines.values()):
            continue
        for key, value in lines["engine"].answers.items():
            if not value.startswith("hits=!"):
                continue
            if key.split(" :: ", 1)[-1].split(":", 1)[-1].startswith("err:") or any(
                    word and word in key for word in exempt):
                continue
            if all(lines[impl].answers.get(key, "").startswith("hits=!")
                   for impl in ("jsdom", "chromium")):
                found.append(f"{name} :: {key}")
    return sorted(found)


def summarise(tally: Tally) -> str:
    return (f"{tally.cases} cases, {tally.graded} graded answers, "
            f"{len(tally.excluded)} excluded, {len(tally.disagreements)} disagreements, "
            f"{len(tally.unanswered)} unanswered, {len(tally.refusals)} refusals")


def read_ledger(path: Path) -> set[str]:
    return reference.read_ledger(path)


def write_ledger(path: Path, keys: list[str], summary: str, header: list[str]) -> None:
    """`make diff-…-write`, and nothing else, touches a ledger file.

    A line means "this engine answers differently from two that agree". A question
    the two references do not agree on is not a line, because there is no third
    opinion to hold the engine to; and a question the engine never answered is not
    a line either, because that is not an answer that differs, it is one that is
    missing.
    """
    lines = list(header) + [f"# {summary}", "#"]
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text("\n".join(lines + sorted(keys)) + "\n", encoding="utf-8")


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
