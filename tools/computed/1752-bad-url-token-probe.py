#!/usr/bin/env python3
"""Measure a `<bad-url-token>` and a call left open, in three engines (#1752).

    python3 tools/computed/1752-bad-url-token-probe.py

CSS Syntax 3 §4.3.6 makes a `url(` whose unquoted value holds a `(`, a quote, or
whitespace followed by anything but `)` a **bad url token**, and §4.3.7 leaves a
function call that never closes. Finding 1514 measured what Phase 1555 left open:
`--x: url(var(--y))` is refused by both references at every door and kept here, and
the unterminated `margin-top: var(--y` written to a `style` attribute is a declaration
for both (`style.length` 3, computed `5px`) and dropped here. `css_url_token_end` (`include/litebird/css/CssText.hpp:226`) already
marks the first bad, so the question is what the doors do with the mark.

Each shape is read at eight doors, and the run is graded by the machinery of
`make diff-vars`, so a line printed here is a line that lane would carry:

  sp        `style.getPropertyValue` after `setAttribute('style', …)`
  cx        `getComputedStyle(el).getPropertyValue`
  txt       `getAttribute('style')`, the attribute as it round-tripped
  cssText   `el.style.cssText`
  len       `el.style.length`
  rule      the same declaration in a stylesheet rule, at `rule.style`
  api       `style.setProperty(prop, value)`, read back at `sp`
  use       the property that reads `--x` back, computed

Printed: `DIFF BOTH` where both references agree and this engine differs (this row's
work), `SPLIT` where the references disagree with each other (held by nothing), and a
count. `tools/computed/1752-bad-url-token-page.py` writes the sibling page that
`tools/watch/try.sh` grades against Chromium.
"""
from __future__ import annotations

import argparse
import sys
import tempfile
from pathlib import Path

REPO = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO / "tools" / "computed"))
sys.path.insert(0, str(REPO / "tools" / "selectors"))

import diff_selectors as reference  # noqa: E402
import grading  # noqa: E402
import vars_corpus  # noqa: E402
import diff_vars  # noqa: E402

#: name, property, value, the property that reads `--x` back
SHAPES = [
    ("paren", "--x", "url(var(--y))", "margin-top"),
    ("paren-empty", "--x", "url(var())", "margin-top"),
    ("paren-nest", "--x", "url(a(b)c)", "margin-top"),
    ("paren-first", "--x", "url((a))", "margin-top"),
    ("paren-outer", "--x", "url((a)b)", "margin-top"),
    ("paren-space", "--x", "url( var(--y) )", "margin-top"),
    ("paren-quote", "--x", 'url("a(b")', "margin-top"),
    ("paren-esc", "--x", r"url(a\28 b)", "margin-top"),
    ("paren-close", "--x", r"url(a\)b)", "margin-top"),
    ("paren-data", "--x", "url(data:x(y)z)", "margin-top"),
    ("paren-args", "--x", "url(a;b)", "margin-top"),
    ("paren-ws", "--x", "url(a b)", "margin-top"),
    ("paren-ws-end", "--x", "url(a )", "margin-top"),
    ("paren-eof", "--x", "url(a", "margin-top"),
    ("paren-ok", "--x", "url(a)", "margin-top"),
    ("paren-extra", "--x", "url(a)) ", "margin-top"),
    ("var-in-fb", "--x", "var(--nope, url(a;b))", "margin-top"),
    ("var-in-fb2", "--x", "var(--nope, url(a(b))", "margin-top"),
    ("func-in-url", "background-image", "url(var(--y))", ""),
    ("func-in-url2", "background-image", "url(image-set(a))", ""),
    ("paren-color", "color", "url(var(--y))", ""),
    ("plain-color", "color", "url(red)", ""),
    ("paren-width", "width", "url(20px)", ""),
    ("unclosed", "--x", "var(--y", "margin-top"),
    ("unclosed-two", "--x", "var(--y) var(--z", "margin-top"),
    ("unclosed-open", "--x", "var( --y", "margin-top"),
    ("unclosed-fn", "--x", "func( --y", "margin-top"),
    ("unclosed-mt", "margin-top", "var(--y", ""),
    ("unclosed-mt2", "margin-top", "calc(5px", ""),
    ("closed-mt", "margin-top", "calc(5px)", ""),
    ("unclosed-arg", "--x", "var(--y, 3px", "margin-top"),
    # the scan's own questions, asked at the doors rather than of the header
    ("bang", "--x", "url(var(--y)) !important", "margin-top"),
    ("upper", "--x", "URL(var(--y))", "margin-top"),
    ("escaped-name", "--x", "url(\76 ar(--y))", "margin-top"),
    ("inner-func", "--x", "func(url(a(b)))", "margin-top"),
    ("at-url", "--x", "@url(a(b))", "margin-top"),
    ("hash-url", "--x", "#url(a(b))", "margin-top"),
    ("eof-nested", "--x", "url(a(b)", "margin-top"),
    ("closed-fb", "--x", "var(--nope, url(a(b)))", "margin-top"),
    ("closed-fb-mt", "margin-top", "var(--y, url(a(b)))", ""),
    # a url that never finds its `)`: nothing is left over, so the declaration stands
    ("eof-open", "--x", "url(a", ""),
    ("eof-ws", "--x", "url(a b", ""),
    ("eof-quote", "--x", 'url("a.png', ""),
    ("eof-paren", "--x", "url(a(b", ""),
    # the row's `g`: a bad url that swallows the declarations written after it
    ("open-color", "--x", "url(a; color: red", ""),
]

DOORS = ["sp", "cx", "txt", "cssText", "len", "rule", "api", "use"]


def build_case(index: int, name: str, prop: str, value: str, use: str) -> dict:
    """One shape, asked at its doors, in the shape `make diff-vars` grades."""
    quote = value.replace("\\", "\\\\").replace("'", "\\'")
    asks: list[list[str]] = [["u1752", f"{name}:{door}"] for door in DOORS if door != "use" or use]
    decl = {f"u1752:{name}:{door}": name for door in DOORS if door != "use" or use}
    lines = ["function OUT(s) { console.log(s); }", *vars_corpus.HELPERS]
    lines.append(f"var P = '{prop}', W = '{quote}'" + (f", U = '{use}';" if use else ";"))
    lines.append("var e = mk(); e.setAttribute('style', '--y:5px;--z:7px;' + P + ':' + W"
                 + (" + ';margin-top:var(--x)'" if use else "") + ");")
    for door in DOORS:
        if door == "use" and not use:
            continue
        body = {
            "sp": "e.style.getPropertyValue(P)",
            "cx": "getComputedStyle(e).getPropertyValue(P)",
            "txt": "e.getAttribute('style')",
            "cssText": "e.style.cssText",
            "len": "e.style.length",
            "rule": "(function(){var s=rule('#q1752{' + P + ':' + W + '}');"
                    "var r=s.sheet.cssRules[0];return r?r.style.getPropertyValue(P):'NORULE';})()",
            "api": "(function(){var d=mk();d.style.setProperty(P,W);return d.style.getPropertyValue(P);})()",
            "use": "getComputedStyle(e)[U]",
        }[door]
        lines.append(f"OUT('u1752:{name}:{door} | hits=' + safe(function () {{ return {body}; }}));")
    lines.extend(vars_corpus.CANARY_CODE)
    html = ("<!DOCTYPE html><html><head><title>1752 bad url</title></head><body><div id=\"host\">"
            "</div>" + vars_corpus.CANARY_HTML + "</body></html>")
    return {"name": f"case-{index:04d}", "html": html,
            "code": "\n".join(lines) + "\n", "asks": asks, "decl": decl, "perturb": None}


def main() -> int:
    cases = [build_case(i + 1, *shape) for i, shape in enumerate(SHAPES)]
    ap = argparse.ArgumentParser(prog="1752-bad-url-token-probe.py", add_help=True)
    ap.add_argument("--binary", default=str(REPO / "build" / "litebird"),
                    help="the engine to ask; pass main's binary to measure what the row mends")
    opts = ap.parse_args()
    args = argparse.Namespace(binary=opts.binary,
                              jsdom=str(REPO / "build" / "jsdom"),
                              reference=str(REPO / "build" / "reference"),
                              jobs=2, timeout=60)
    workdir = Path(tempfile.mkdtemp(prefix="1752-"))
    engine = {c["name"]: reference.run_engine(args.binary, c, workdir, args.timeout) for c in cases}
    jsdom = reference.run_jsdom(cases, Path(args.jsdom), args.jobs, args.timeout)
    chromium = reference.run_chromium(cases, args.reference, args.timeout)
    tally = grading.grade(cases, engine, jsdom, chromium, grading.Tally(), vars_corpus.CANARY)
    graded = 0
    for case in cases:
        for element, key in case["asks"]:
            k = f"{case['name']} :: {element}:{key}"
            mine = grading.field(engine[case["name"]], f"{element}:{key}")
            js = grading.field(jsdom[case["name"]], f"{element}:{key}")
            ch = grading.field(chromium[case["name"]], f"{element}:{key}")
            graded += 1
            if js is not None and js == ch:
                if mine != js:
                    print(f"DIFF BOTH  {k}  ours={mine!r} refs={js!r}")
            else:
                print(f"SPLIT      {k}  ours={mine!r} jsdom={js!r} chrome={ch!r}")
    print(f"\n{len(cases)} shapes, {graded} graded reads; "
          f"{len(tally.disagreements)} where both references agree and this engine differs, "
          f"{len(tally.excluded)} where the references split, "
          f"{len(tally.refusals)} refusals, {len(tally.unanswered)} unanswered")
    for line in tally.refusals[:6] + tally.unanswered[:6]:
        print("  note:", line)
    return 0


if __name__ == "__main__":
    sys.exit(main())
