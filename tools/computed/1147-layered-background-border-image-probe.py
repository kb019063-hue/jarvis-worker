"""Measure the two pieces task 963 left open, in three engines.

Piece 1: a multi-layer `background` shorthand reads back composed from its
per-layer longhands (absolute since Phase 963), Chromium's layered order,
instead of its stored text. Piece 2: a `border-image` shorthand reads back
declared and computed, composed from its longhands.

Run from the repository root: `python3 tools/computed/1147-layered-background-border-image-probe.py`
(builds nothing; needs build/litebird, build/jsdom, build/reference). The
pages carry <base href="http://example.test/dir/index.html"> so all three
engines resolve `url(x.png)` to `http://example.test/dir/x.png`, which is the
address the task file records.
"""
from pathlib import Path
import json
import subprocess
import sys
import tempfile
import os

sys.path.insert(0, 'tools/selectors')
import diff_selectors as ref

PAGE_URL = "http://example.test/dir/index.html"

# (name, where, style text, properties to ask)
# where: 'inline' puts it on a style attribute of #x, 'rule' into <style> for #y,
# 'both' writes the same text in both places.
CASES = [
    ("b0-task",    "both",   "background:url(x.png),url(y.png) red;background-color:blue",
     ["background"]),
    ("b1-934",     "both",   "background:url(x.png) red;background-color:blue",
     ["background"]),
    ("b2-nocolor", "both",   "background:url(x.png),url(y.png)", ["background"]),
    ("b3-kw",      "both",   "background:url(x.png) no-repeat 10px 20px,url(y.png) repeat-x blue",
     ["background"]),
    ("b4-grad",    "both",   "background:linear-gradient(red,blue),url(y.png) red", ["background"]),
    ("b5-long",    "both",   "background-image:url(x.png),url(y.png);background-color:blue",
     ["background"]),
    ("b6-three",   "both",   "background:url(x.png),url(y.png),url(z.png) no-repeat", ["background"]),
    ("b7-color",   "both",   "background:red", ["background"]),
    ("b0-lh",      "rule",   "background:url(x.png),url(y.png) red;background-color:blue",
     ["background-image", "background-repeat", "background-attachment", "background-position",
      "background-size", "background-origin", "background-clip", "background-color"]),
    ("i0-round",   "inline", "border-image:url(img.png) 30 round",
     ["border-image", "border-image-source", "border-image-slice", "border-image-width",
      "border-image-outset", "border-image-repeat"]),
    ("i1-no rep",  "inline", "border-image:url(img.png) 30", ["border-image"]),
    ("i2-full",    "inline", "border-image:url(img.png) 30 / 10 / 5 round space",
     ["border-image"]),
    ("i3-long",    "inline", "border-image-source:url(img.png);border-image-slice:30;border-image-repeat:round",
     ["border-image"]),
    ("i3-lh-rd",   "inline", "border-image-source:url(img.png);border-image-slice:30;border-image-repeat:round",
     ["border-image-source", "border-image-slice", "border-image-width",
      "border-image-outset", "border-image-repeat"]),
    ("i4-rule",    "rule",   "border-image:url(img.png) 30 round", ["border-image"]),
]

BASE = '<base href="%s">' % PAGE_URL


def build(case):
    name, where, style, props = case
    rules = '<style>#y{%s}</style>' % style if where in ("rule", "both") else ''
    inline = ' style="%s"' % style if where in ("inline", "both") else ''
    html = ('<!doctype html><html><head>%s%s</head><body>'
            '<div id="x"%s>t</div><div id="y">t</div></body></html>' % (BASE, rules, inline))
    lines = ["function OUT(s) { console.log(s); }"]
    for tag, el in (("x", "document.getElementById('x')"), ("y", "document.getElementById('y')")):
        for prop in props:
            lines.append("OUT('%s decl %s | hits='+%s.style.getPropertyValue('%s'));" % (tag, prop, el, prop))
            lines.append("OUT('%s comp %s | hits='+getComputedStyle(%s).getPropertyValue('%s'));"
                         % (tag, prop, el, prop))
    lines.append("OUT('end | hits=reached');")
    return {"name": name, "html": html, "code": "\n".join(lines)}


def run_engine(binary, case, workdir, timeout):
    page = workdir / (case["name"] + ".html")
    script = workdir / (case["name"] + ".js")
    page.write_text(case["html"], encoding="utf-8")
    script.write_text(case["code"], encoding="utf-8")
    done = subprocess.run([binary, "--url=" + PAGE_URL, "--run-script", str(script), str(page)],
                          capture_output=True, timeout=timeout)
    text = done.stdout.decode("utf-8", "replace")
    if done.returncode != 0:
        return ["ENGINE EXIT %d: %s" % (done.returncode,
                done.stderr.decode("utf-8", "replace").strip()[-160:])]
    order, answers, canary = ref.parse_output(text)
    return answers.values() if hasattr(answers, 'values') else [answers.get(k, '') for k in order]


def main():
    cases = [build(case) for case in CASES]
    labels = {c["name"]: case[0] for c, case in zip(cases, CASES)}
    engine = "build/litebird"
    jsdom = None
    chromium = None
    if "--references" in sys.argv:
        jsdom = ref.run_jsdom(cases, Path("build/jsdom"), 2, 40)
        chromium = ref.run_chromium(cases, "build/reference", 40)
    with tempfile.TemporaryDirectory() as tmp:
        for case in cases:
            print("\n==", case["name"])
            ours = run_engine(engine, case, Path(tmp), 40)
            for line in ours:
                print("  E", line)
            if jsdom is not None:
                for line in jsdom[case["name"]].answers.values():
                    print("  J", line)
            if chromium is not None:
                for line in chromium[case["name"]].answers.values():
                    print("  C", line)


if __name__ == "__main__":
    main()
