#!/usr/bin/env python3
"""Checks `Intl.Segmenter` against Node's, string by string.

Why this exists
---------------
Unicode's `SentenceBreakTest.txt` (run by `make sentence-conformance`) states
each sentence-boundary rule in isolation, on strings two or three code points
long. What it cannot say is whether the engine's boundaries agree with a real
ICU on text a page would actually segment -- abbreviations, quotes, ellipses,
CJK, Cyrillic, RTL, a combining mark on a full stop. Node v22.22.3 carries
ICU 78.2 on Unicode 17.0, the same database the vendored property file is
from, so a string both engines segment differently is a defect in one of them.

The same corpus is asked of all three granularities, so a change to the
sentence rules cannot quietly move a word or grapheme boundary.

Usage
-----
    python3 tools/conformance/verify_intl_segmenter.py build/litebird
    python3 tools/conformance/verify_intl_segmenter.py build/litebird --show 20
    python3 tools/conformance/verify_intl_segmenter.py --list
    python3 tools/conformance/verify_intl_segmenter.py --self-test

`--self-test` compares this harness against itself on a pair of fixed answers,
so a comparison that has stopped noticing a difference is visible before it is
trusted. Node is required: with no `node` on `PATH` the run exits 2 rather
than reporting a success it did not establish.
"""

from __future__ import annotations

import argparse
import json
import shutil
import subprocess
import sys

# The corpus. A string per line of the UAX #29 rules that have something to
# disagree about, then real text in the scripts the engine's other tables
# cover.
CORPUS: list[tuple[str, str]] = [
    ("", "an empty string"),
    ("A", "one letter, no terminator"),
    ("abc", "three letters, no terminator"),
    ("Hello there. How are you? I am fine!", "three sentences"),
    ("Dr. Smith went home. He slept.", "an abbreviation is not a sentence end"),
    ("The U.S.A. is big. Really.", "initials and a final stop"),
    ("etc.) The end.", "a close before the space"),
    ("One line\nTwo lines. Three.", "a paragraph separator"),
    ("\n\nA\n\nB\n\n", "only paragraph separators"),
    ("Hi.  \n  Bye.", "spaces either side of a newline"),
    ("a.b", "SB8 keeps a lower-case letter attached to the stop"),
    ("a. b", "a space and a lower-case letter"),
    ("A. B. C", "upper-case initials break"),
    ("x!y", "an exclamation mark and a letter, no space"),
    ("x? y", "a question mark and a space"),
    ("Wait... what? Yes!", "an ellipsis"),
    ("e.g. this and i.e. that. Ok.", "two abbreviations"),
    ("See Fig. 3 for details. Then stop.", "a number after an abbreviation"),
    ("Price is 3.14 dollars. Fine.", "a decimal point is not a terminator"),
    ("1.5 a. 2", "digits on both sides of the stop"),
    ("He said \"hi.\" Then left.", "a quoted sentence"),
    ("(He left.) She stayed.", "parentheses"),
    ("No.\tYes.", "a tab after the stop"),
    ("\u00a1Hola! \u00bfQu\u00e9 tal? Bien.", "inverted punctuation"),
    ("\u041c\u043e\u0441\u043a\u0432\u0430. \u0421\u0442\u043e\u043b\u0438\u0446\u0430. \u0420\u043e\u0441\u0441\u0438\u044f!", "Cyrillic"),
    ("\u6771\u4eac\u306b\u884c\u3063\u305f\u3002\u697d\u3057\u304b\u3063\u305f\uff01", "CJK full stops"),
    ("\ubc14\ubcf4. \uc9c4\uc9dc?", "Hangul"),
    ("\u0645\u0631\u062d\u0628\u0627. \u0643\u064a\u0641 \u062d\u0627\u0644\u0643\u061f", "Arabic"),
    ("\u05e9\u05dc\u05d5\u05dd. \u05de\u05d4 \u05e9\u05dc\u05d5\u05de\u05da?", "Hebrew"),
    ("A. \u0301B", "a combining mark after the space"),
    ("etc.)\u0301 The end.", "a combining mark on a close"),
    ("\u2060e\u2060t\u2060c\u2060.\u2060 T\u2060h\u2060e", "word joiners between every character"),
    ("One sentence. Two.\n\nThree\n", "newlines and a text end"),
    ("\u00bfQu\u00e9? \u00a1S\u00ed! \u00bfNo?", "three inverted marks"),
    ("Fig. 3, p. 4. Done.", "two abbreviations in a row"),
    ("Mr. and Mrs. Smith arrived. Late.", "titles"),
    ("It costs $3.50. Cheap.", "a currency amount"),
    ("Ends with a stop.", "one sentence"),
    ("Ends with a stop. ", "a trailing space"),
    ("  Starts with spaces. Then stops.", "leading spaces"),
]


def node_answers(granularity: str) -> list[str]:
    script = r"""
const granularity = process.argv[1];
const corpus = JSON.parse(process.argv[2]);
const seg = new Intl.Segmenter('en', {granularity});
for (const text of corpus) {
  const parts = [];
  for (const part of seg.segment(text)) parts.push([part.segment, part.index]);
  console.log(JSON.stringify(parts));
}
"""
    texts = [text for text, _ in CORPUS]
    finished = subprocess.run(
        ["node", "-e", script, granularity, json.dumps(texts)],
        capture_output=True, text=True, timeout=300, check=False,
    )
    if finished.returncode != 0:
        raise SystemExit("node failed: " + finished.stderr.strip()[:400])
    return [line for line in finished.stdout.splitlines() if line.strip()]


def engine_answers(binary: str, granularity: str) -> list[str]:
    texts = json.dumps([text for text, _ in CORPUS])
    script = (
        "var granularity = %s; var texts = %s;\n"
        "var seg = new Intl.Segmenter('en', {granularity: granularity});\n"
        "for (var i = 0; i < texts.length; i++) {\n"
        "  var parts = [];\n"
        "  var it = seg.segment(texts[i])[Symbol.iterator]();\n"
        "  for (var step = it.next(); !step.done; step = it.next()) {\n"
        "    parts.push([step.value.segment, step.value.index]);\n"
        "  }\n"
        "  console.log(JSON.stringify(parts));\n"
        "}\n" % (json.dumps(granularity), texts)
    )
    finished = subprocess.run(
        [binary, "--run-js", script],
        capture_output=True, text=True, timeout=300, check=False,
    )
    lines = [line for line in finished.stdout.splitlines() if line.strip()]
    if len(lines) < len(CORPUS):
        raise SystemExit(
            "the engine printed %d lines for %d strings: %s"
            % (len(lines), len(CORPUS), finished.stderr.strip()[:400])
        )
    return lines[: len(CORPUS)]


# The disagreements this corpus is allowed to have, and why. The protocol is
# tests/wpt/expected-failures.txt's: a named string that starts to agree has to
# come off the list, and one that disagrees without being named fails the run.
NAMED: dict[str, dict[str, str]] = {
    "word": {
        "CJK full stops": "dictionary words: ICU segments Han and Kana by its dictionary, "
                          "which this engine does not have (Phase 1551's named remainder)",
        "Hangul": "dictionary words: the same, for Hangul",
    },
}


def compare(granularity: str, node: list[str], engine: list[str], show: int) -> int:
    named = NAMED.get(granularity, {})
    failures = 0
    for (text, why), want, got in zip(CORPUS, node, engine):
        if want == got:
            if why in named:
                failures += 1
                print("%s: %s is listed as a disagreement and now agrees -- take it off the list"
                      % (granularity, why))
            continue
        if why in named:
            continue
        failures += 1
        if failures <= show:
            print("%s: %s" % (granularity, why))
            print("  text  %s" % json.dumps(text))
            print("  node  %s" % want)
            print("  lite  %s" % got)
    return failures


def self_test() -> int:
    ok = compare("sentence", ['[["a",0]]', '[["b",0]]'], ['[["a",0]]', '[["b",0]]'], 10) == 0
    caught = compare("sentence", ['[["a",0]]'], ['[["a",1]]'], 0) == 1
    if not (ok and caught):
        print("self-test: the comparison %s" % ("did not agree on equal answers" if not ok else "missed a difference"))
        return 1
    print("self-test: equal answers pass, one changed index is one difference")
    return 0


def main(argv: list[str]) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("binary", nargs="?", default="build/litebird")
    parser.add_argument("--show", type=int, default=10, help="print this many differences per granularity")
    parser.add_argument("--list", action="store_true", help="list the corpus and exit")
    parser.add_argument("--self-test", action="store_true", help="check the comparison itself")
    args = parser.parse_args(argv)

    if args.self_test:
        return self_test()
    if args.list:
        for text, why in CORPUS:
            print("%-24s %s" % (json.dumps(text)[:22], why))
        return 0
    if shutil.which("node") is None:
        print("no node on PATH: this check compares against Node and cannot guess")
        return 2

    total = 0
    for granularity in ("sentence", "word", "grapheme"):
        node = node_answers(granularity)
        engine = engine_answers(args.binary, granularity)
        failures = compare(granularity, node, engine, args.show)
        total += failures
        agreeing = sum(1 for want, got in zip(node, engine) if want == got)
        listed = len(NAMED.get(granularity, {}))
        print(
            "Intl.Segmenter %s: %d/%d strings agree with Node v22.22.3%s"
            % (granularity, agreeing, len(CORPUS),
               ", %d listed" % listed if listed else "")
            + ("" if failures else " (PASS)")
        )
    return 0 if total == 0 else 1


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
