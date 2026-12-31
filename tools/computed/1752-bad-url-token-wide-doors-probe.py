#!/usr/bin/env python3
"""The row's shapes at doors the row never asked (1752's leftovers, widened).

    python3 tools/computed/1752-bad-url-token-wide-doors-probe.py [record.txt] [--binary build/litebird]

`tools/computed/1752-bad-url-token-probe.py` asks 45 shapes at eight doors — the attribute,
the computed read, the attribute text, `cssText`, `length`, a sheet rule, `setProperty` and the
longhand. This asks the same KIND of value (a `<bad-url-token>`, an unterminated call, an escape
that is a character) at 25 shapes and at the fourteen doors that row did not: the four it does
ask, plus a rule inside `@media`, that rule's own computed read, a rule's `cssText` rewritten
back through the setter, the `@supports` rule door, the `CSS.supports()` function door, a
declaration inside a `@keyframes` block, the priority the same call leaves, whether a custom
property reaches a child, removing the declaration after it is refused, and the four voices of
`tools/watch/try.sh` — `--only`, `--binary`, `--jsdom`, `--reference`.

Graded the way the row's instrument is: a read where jsdom 31.0.0 and Chromium 158 agree and
this engine differs is a disagreement to mend (`DIFF BOTH`); a read where the references split is
a difference to record, not to fix (`SPLIT`). The four `try.sh` doors have no jsdom, so they can
only ever come out SPLIT or DEAD. A case whose reference reads came back empty is DEAD, not
agreement — which is what happens when `build/litebird` is missing, so run `make -j2 all` first.
With a path as the first argument the whole table is written there too.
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

VALUES = [
    ("url-paren", "--x", "url(a(b))"),
    ("url-ws", "--x", "url(a b)"),
    ("url-ws-eof", "--x", "url(a b"),
    ("url-paren-eof", "--x", "url(a(b"),
    ("url-open", "--x", "url(a"),
    ("url-quote-eof", "--x", 'url("a.png'),
    ("url-escape", "--x", r"url(a\28 b)"),
    ("url-quoted", "--x", 'url("a(b")'),
    ("func-in-url", "--x", "func(url(a(b)))"),
    ("url-in-fb", "--x", "var(--nope, url(a(b)))"),
    ("var-eof", "--x", "var(--y"),
    ("calc-eof", "--x", "calc(var(--y"),
    ("string-eof", "--x", '"a(b'),
    ("func-eof", "--x", "rgb(1, 1"),
    ("image-set", "--x", "url(image-set(a))"),
    ("url-data", "--x", "url(data:x(y)z)"),
    ("url-space-args", "--x", "url( var(--y) )"),
    ("mask-paren", "mask-image", "url(a(b))"),
    ("mask-eof", "mask-image", "url(a"),
    ("mask-image-set", "mask-image", "image-set(url(a.png) 1x"),
    ("bg-paren", "background-image", "url(a(b))"),
    ("list-paren", "list-style-image", "url(a(b))"),
    ("color-eof", "color", "rgb(1, 1"),
    ("mt-var-eof", "margin-top", "var(--y"),
    ("mt-calc-eof", "margin-top", "calc(var(--y"),
]

#: the doors, each a JS expression over P (the property), W (the value), e (the element)
DOORS = {
    "attr": "e.style.getPropertyValue(P)",
    "len": "(function(){var d=mk();d.setAttribute('style','--y:5px;--z:7px;'+P+':'+W);"
           "return d.style.length;})()",
    "echo": "(function(){var d=mk();d.setAttribute('style','--y:5px;--z:7px;'+P+':'+W);"
            "return d.style.cssText;})()",
    "cx": "getComputedStyle(e).getPropertyValue(P)",
    "sheet": "(function(){var s=rule('#w1{'+P+':'+W+'}');var r=s.sheet.cssRules[0];"
             "return r?r.style.getPropertyValue(P):'NORULE';})()",
    "sheetcss": "(function(){var s=rule('#w1{--k:1px;'+P+':'+W+'}');var r=s.sheet.cssRules[0];"
                "return r?r.cssText:'NORULE';})()",
    "media": "(function(){var s=rule('@media all{#w2{'+P+':'+W+'}}');"
             "var m=s.sheet.cssRules[0];if(!m||!m.cssRules)return 'NOMEDIA';"
             "var r=m.cssRules[0];return r?r.style.getPropertyValue(P):'NORULE';})()",
    "mediacx": "(function(){rule('#w2{'+P+':'+W+'}');"
               "var s=rule('@media all{#w2{'+P+':'+W+'}}');"
               "var m=s.sheet.cssRules[0];if(!m||!m.cssRules)return 'NOMEDIA';"
               "var d=document.createElement('div');d.id='w2';document.body.appendChild(d);"
               "return getComputedStyle(d).getPropertyValue(P);})()",
    "supportsat": "(function(){var s=rule('@supports (color:red){#w3{'+P+':'+W+'}}');"
                  "var q=s.sheet.cssRules[0];if(!q||!q.cssRules)return 'NOSUPPORTS';"
                  "var r=q.cssRules[0];return r?r.style.getPropertyValue(P):'NORULE';})()",
    "keyframe": "(function(){var s=rule('@keyframes k1752{from{'+P+':'+W+'}}');"
                "var q=s.sheet.cssRules[0];if(!q||!q.cssRules)return 'NOKEYFRAMES';"
                "var r=q.cssRules[0];return r&&r.style?r.style.getPropertyValue(P):'NOKF';})()",
    "supports": "(function(){try{return String(CSS.supports(P,W));}catch(x){return '!'+x.name;}})()",
    "prio": "(function(){var d=mk();d.style.setProperty(P,W,'important');"
            "return d.style.getPropertyValue(P)+'|'+d.style.getPropertyPriority(P);})()",
    "inherit": "(function(){var p=mk();p.setAttribute('style','--x:'+W);"
               "var c=document.createElement('div');p.appendChild(c);document.body.appendChild(p);"
               "return getComputedStyle(c).getPropertyValue('--x');})()",
    "remove": "(function(){var d=mk();d.style.setProperty(P,W);d.style.removeProperty(P);"
              "return '['+d.style.getPropertyValue(P)+']'+d.style.length;})()",
}


def build_case(index: int, name: str, prop: str, value: str) -> dict:
    quote = value.replace("\\", "\\\\").replace("'", "\\'")
    asks = [[f"wide{name}", f"{name}:{door}"] for door in DOORS]
    decl = {f"wide{name}:{name}:{door}": name for door in DOORS}
    lines = ["function OUT(s) { console.log(s); }", *vars_corpus.HELPERS]
    lines.append(f"var P = '{prop}', W = '{quote}';")
    lines.append("var e = mk(); e.setAttribute('style', '--y:5px;' + P + ':' + W);")
    for door, body in DOORS.items():
        lines.append(f"OUT('wide{name}:{name}:{door} | hits=' + safe(function () {{ return {body}; }}));")
    lines.extend(vars_corpus.CANARY_CODE)
    html = ("<!DOCTYPE html><html><head><title>1752 wide doors</title></head><body><div id=\"host\">"
            "</div>" + vars_corpus.CANARY_HTML + "</body></html>")
    return {"name": f"case-{index:04d}", "html": html,
            "code": "\n".join(lines) + "\n", "asks": asks, "decl": decl, "perturb": None}


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("record", nargs="?", default="",
                    help="write the whole table here as well")
    ap.add_argument("--binary", default=str(REPO / "build" / "litebird"))
    ap.add_argument("--jsdom", default=str(REPO / "build" / "jsdom"))
    ap.add_argument("--reference", default=str(REPO / "build" / "reference"))
    ap.add_argument("--only", default="", help="ask only the named shapes (comma separated)")
    opts = ap.parse_args()
    wanted = [s.strip() for s in opts.only.split(",") if s.strip()]
    shapes = [s for s in VALUES if not wanted or s[0] in wanted]
    cases = [build_case(i + 1, *s) for i, s in enumerate(shapes)]
    workdir = Path(tempfile.mkdtemp(prefix="wide-"))
    engine = {c["name"]: reference.run_engine(opts.binary, c, workdir, 60) for c in cases}
    jsdom = reference.run_jsdom(cases, Path(opts.jsdom), 2, 60)
    chromium = reference.run_chromium(cases, Path(opts.reference), 60)
    both = split = dead = 0
    lines = []

    def emit(text):
        lines.append(text)
        print(text)

    for case in cases:
        for element, key in case["asks"]:
            mine = grading.field(engine[case["name"]], f"{element}:{key}")
            js = grading.field(jsdom[case["name"]], f"{element}:{key}")
            ch = grading.field(chromium[case["name"]], f"{element}:{key}")
            if js is None or ch is None or js == "undefined" or ch == "undefined":
                dead += 1
                emit(f"DEAD       {key}  ours={mine!r} jsdom={js!r} chrome={ch!r}")
            elif js != ch:
                split += 1
                emit(f"SPLIT      {key}  ours={mine!r} jsdom={js!r} chrome={ch!r}")
            elif mine != js:
                both += 1
                emit(f"DIFF BOTH  {key}  ours={mine!r} refs={js!r}")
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
