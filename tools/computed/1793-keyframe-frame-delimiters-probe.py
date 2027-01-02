#!/usr/bin/env python3
"""Declarations written inside a `@keyframes` frame, at the doors the CSSOM gives them.

    python3 tools/computed/1793-keyframe-frame-delimiters-probe.py [record.txt] [--binary build/litebird]

The row before this one (Phase 1752) ended with eight graded reads where jsdom 31.0.0 and
Chromium 158.0.8127.0 agree and this engine differs, all of them declarations written inside a
`@keyframes` block, and said the reason was that such a declaration is tokenized by nothing.
That was the visible part of a larger thing: the scanner that cuts a frame out of a
`@keyframes` block hands its declarations a text with every `{`, `(` and `[` removed from it.
This asks that family on its own — 20 values that hold a delimiter —
a `<bad-url-token>`, an unterminated url, an unclosed `var(`/`calc(`/`rgb(`, a block, a
bracket, a string, a comment, at the eighteen doors the keyframe object model and its neighbours give the same text: the
value read back, the count, the frame's own `cssText` and the rule's, how many frames the
rule still has, whether the declaration that follows survives, whether the frame after it
does, the same value written through the frame's `style.setProperty`, appended as a new
frame with `appendRule`, the same sheet inside an `@media` rule, and the same value written
or read at a style rule's own `CSSStyleDeclaration` and at a `style` attribute — the last
three because a door that agrees at the sheet does not promise to agree at the write.

Graded the way Phase 1752's instruments are: a read where the two references agree and this
engine differs is a disagreement to mend (DIFF BOTH); a read where the references split is
one to record (SPLIT); a read that came back empty is DEAD, which is what happens when
`build/litebird` is missing — run `make -j2 all` first.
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

#: name, property, value — every one of them holds a delimiter of some kind
VALUES = [
    ("plain", "--x", "5px"),
    ("url-ws", "--x", "url(a b)"),
    ("url-paren", "--x", "url(a(b))"),
    ("url-paren-eof", "--x", "url(a(b"),
    ("url-open", "--x", "url(a"),
    ("url-quote-eof", "--x", 'url("a.png'),
    ("url-escape", "--x", r"url(a\28 b)"),
    ("url-quoted", "--x", 'url("a(b")'),
    ("url-semi", "--x", "url(a; color: red"),
    ("var-eof", "--x", "var(--y"),
    ("calc-eof", "--x", "calc(var(--y"),
    ("func-eof", "--x", "rgb(1, 1"),
    ("block", "--x", "{a; top: 7px}"),
    ("bracket", "--x", "[a; b]"),
    ("string-semi", "--x", '"a;b"'),
    ("url-comment", "--x", "url(a/*q*/b)"),
    ("bang", "--x", "url(a(b)) !important"),
    ("url-paren-close", "--x", "url(a(b)"),
    ("url-brace", "--x", "url(a{b)"),
    ("mask-eof", "mask-image", "url(a"),
    ("mt-var-eof", "margin-top", "var(--y"),
    ("image-set", "mask-image", "image-set(url(a.png) 1x"),
]

#: the keyframes text each door parses, with the shape's property and value inside frame 0
TEXT = ("'@keyframes ' + NAME + ' { 0% { ' + P + ':' + W + '; color: red } 50% { top: 3px } }'")
MEDIA = ("'@media all { @keyframes ' + NAME + ' { 0% { ' + P + ':' + W + '; color: red } } }'")

#: the doors: each is a JS expression over P, W and NAME
DOORS = {
    "get": "(function(){var s=rule(%s);var q=s.sheet.cssRules[0];if(!q)return 'NOKF';"
           "var r=q.cssRules[0];return r&&r.style?r.style.getPropertyValue(P):'NOFRAME';})()" % TEXT,
    "len": "(function(){var s=rule(%s);var q=s.sheet.cssRules[0];if(!q)return 'NOKF';"
           "var r=q.cssRules[0];return r?String(r.style.length):'NOFRAME';})()" % TEXT,
    "text": "(function(){var s=rule(%s);var q=s.sheet.cssRules[0];if(!q)return 'NOKF';"
            "var r=q.cssRules[0];return r?r.style.cssText.replace(/\\n/g,'\\\\n'):'NOFRAME';})()" % TEXT,
    "ftext": "(function(){var s=rule(%s);var q=s.sheet.cssRules[0];if(!q)return 'NOKF';"
             "var r=q.cssRules[0];return r?r.cssText.replace(/\\n/g,'\\\\n'):'NOFRAME';})()" % TEXT,
    "ruletext": "(function(){var s=rule(%s);var q=s.sheet.cssRules[0];return q?q.cssText.replace(/\\n/g,'\\\\n'):'NOKF';})()" % TEXT,
    "frames": "(function(){var s=rule(%s);var q=s.sheet.cssRules[0];"
              "return q&&q.cssRules?String(q.cssRules.length):'NOKF';})()" % TEXT,
    "after": "(function(){var s=rule(%s);var q=s.sheet.cssRules[0];if(!q)return 'NOKF';"
             "var r=q.cssRules[0];return r?r.style.getPropertyValue('color'):'NOFRAME';})()" % TEXT,
    "next": "(function(){var s=rule(%s);var q=s.sheet.cssRules[0];if(!q)return 'NOKF';"
            "var r=q.cssRules[1];return r?r.style.top:'NOFRAME2';})()" % TEXT,
    "write": "(function(){var s=rule('@keyframes ' + NAME + ' { 0% { } }');var q=s.sheet.cssRules[0];"
             "var r=q.cssRules[0];r.style.setProperty(P,W);"
             "return r.style.getPropertyValue(P)+'|'+r.style.length;})()",
    "append": "(function(){var s=rule('@keyframes ' + NAME + ' { 0% { } }');var q=s.sheet.cssRules[0];"
              "q.appendRule('40% { ' + P + ':' + W + '; color: red }');"
              "var r=q.cssRules[q.cssRules.length-1];"
              "return String(q.cssRules.length)+'|'+r.style.getPropertyValue(P)+'|'+r.style.getPropertyValue('color');})()",
    "media": "(function(){var s=rule(%s);var m=s.sheet.cssRules[0];if(!m||!m.cssRules)return 'NOMEDIA';"
             "var q=m.cssRules[0];if(!q||!q.cssRules)return 'NOKF';"
             "var r=q.cssRules[0];return r?r.style.getPropertyValue(P):'NOFRAME';})()" % MEDIA,
    "mframes": "(function(){var s=rule(%s);var m=s.sheet.cssRules[0];if(!m||!m.cssRules)return 'NOMEDIA';"
               "var q=m.cssRules[0];return q&&q.cssRules?String(q.cssRules.length):'NOKF';})()" % MEDIA,
    # the same text read at a style rule's door, and written at one: the sheet's own
    # reading of the block against the door a page writes through
    "ruleget": "(function(){var s=rule('#w1{--k:1px;' + P + ':' + W + '}');var r=s.sheet.cssRules[0];"
               "return r?r.style.getPropertyValue(P):'NORULE';})()",
    "rulelen": "(function(){var s=rule('#w1{--k:1px;' + P + ':' + W + '}');var r=s.sheet.cssRules[0];"
               "return r?String(r.style.length):'NORULE';})()",
    "rulewrite": "(function(){var s=rule('#w2{--k:1px}');var r=s.sheet.cssRules[0];"
                 "r.style.setProperty(P,W);return r.style.getPropertyValue(P)+'|'+r.style.length;})()",
    "elemlen": "(function(){var d=mk();d.style.setProperty('--k','1px');d.style.setProperty(P,W);"
               "return d.style.getPropertyValue(P)+'|'+d.style.length;})()",
    # what a page wrote to a rule's own style, read back as the rule's text
    "rewrote": "(function(){var s=rule('#w3{--k:1px}');var r=s.sheet.cssRules[0];"
               "r.style.setProperty(P,W);return r.cssText;})()",
    "frewrote": "(function(){var s=rule('@keyframes k3 { 0% { --k: 1px } }');var q=s.sheet.cssRules[0];"
                "var r=q.cssRules[0];r.style.setProperty(P,W);return q.cssText.replace(/\\n/g,'\\\\n');})()",
}


def build_case(index: int, name: str, prop: str, value: str) -> dict:
    quote = value.replace("\\", "\\\\").replace("'", "\\'")
    asks = [[f"kf{name}", f"{name}:{door}"] for door in DOORS]
    decl = {f"kf{name}:{name}:{door}": name for door in DOORS}
    lines = ["function OUT(s) { console.log(s); }", *vars_corpus.HELPERS]
    lines.append(f"var P = '{prop}', W = '{quote}', NAME = 'kf{name}';")
    for door, body in DOORS.items():
        lines.append(f"OUT('kf{name}:{name}:{door} | hits=' + safe(function () {{ return {body}; }}));")
    lines.extend(vars_corpus.CANARY_CODE)
    html = ("<!DOCTYPE html><html><head><title>1793 keyframe declarations</title></head><body>"
            "<div id=\"host\"></div>" + vars_corpus.CANARY_HTML + "</body></html>")
    return {"name": f"case-{index:04d}", "html": html,
            "code": "\n".join(lines) + "\n", "asks": asks, "decl": decl, "perturb": None}


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("record", nargs="?", default="", help="write the whole table here as well")
    ap.add_argument("--binary", default=str(REPO / "build" / "litebird"))
    ap.add_argument("--jsdom", default=str(REPO / "build" / "jsdom"))
    ap.add_argument("--reference", default=str(REPO / "build" / "reference"))
    ap.add_argument("--only", default="", help="ask only the named shapes (comma separated)")
    opts = ap.parse_args()
    wanted = [s.strip() for s in opts.only.split(",") if s.strip()]
    shapes = [s for s in VALUES if not wanted or s[0] in wanted]
    cases = [build_case(i + 1, *s) for i, s in enumerate(shapes)]
    workdir = Path(tempfile.mkdtemp(prefix="kf-"))
    engine = {c["name"]: reference.run_engine(opts.binary, c, workdir, 60) for c in cases}
    jsdom = reference.run_jsdom(cases, Path(opts.jsdom), 2, 60)
    chromium = reference.run_chromium(cases, Path(opts.reference), 60)
    both = split = dead = 0
    lines = []
    for case in cases:
        for element, key in case["asks"]:
            mine = grading.field(engine[case["name"]], f"{element}:{key}")
            js = grading.field(jsdom[case["name"]], f"{element}:{key}")
            ch = grading.field(chromium[case["name"]], f"{element}:{key}")
            if js is None or ch is None or js == "undefined" or ch == "undefined":
                dead += 1
                lines.append(f"DEAD       {key}  ours={mine!r} jsdom={js!r} chrome={ch!r}")
            elif js != ch:
                split += 1
                lines.append(f"SPLIT      {key}  ours={mine!r} jsdom={js!r} chrome={ch!r}")
            elif mine != js:
                both += 1
                lines.append(f"DIFF BOTH  {key}  ours={mine!r} refs={js!r}")
    for line in lines:
        print(line)
    if opts.record:
        p = Path(opts.record)
        p.parent.mkdir(parents=True, exist_ok=True)
        with open(p, "w") as fh:
            fh.write("\n".join(lines) + "\n")
    graded = len(cases) * len(DOORS)
    print(f"\n{len(cases)} shapes, {len(DOORS)} doors, {graded} reads; "
          f"{both} where both references agree and this engine differs, "
          f"{split} where the references split, {dead} unanswered")
    return 0


if __name__ == "__main__":
    sys.exit(main())
