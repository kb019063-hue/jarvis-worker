"""Measure the two shapes row 172 (task 1155) holds, in three engines.

Piece 1: a layered `background`'s stored `background-position` list loses the
slot of every layer that names no position, so the computed list is out of
order where layers differ, is read on the wrong axis for a single keyword,
and does not collapse when `background-image` cuts the layers to one. Piece
2: a one-layer `background` followed by a longhand with a list
(`background-position: left top, right bottom`) neither composes `background`
in cssText nor reads it back.

Run from the repository root:
`python3 tools/computed/1184-layered-background-position-probe.py [--references]`
(needs build/litebird; `--references` adds build/jsdom 31.0.0 and
build/reference 158.0.0). The pages carry
<base href="http://example.test/dir/index.html"> so all three engines
resolve `url(x.png)` to the same address.
"""
from pathlib import Path
import subprocess
import sys
import tempfile

sys.path.insert(0, 'tools/selectors')
import diff_selectors as ref

PAGE_URL = "http://example.test/dir/index.html"
BASE = '<base href="%s">' % PAGE_URL

FULL = ["background-image", "background-position", "background-size", "background-repeat",
        "background-attachment", "background-origin", "background-clip", "background-color",
        "background"]
P2 = ["background", "background-image", "background-position", "background-repeat",
      "background-color"]

# (name, attribute style text or None, setProperty ops or None, rule style or None, reads)
CASES = [
    ("full-attr-allmissing", "background:none, none red", None, "", FULL),
    ("full-set-allmissing", None, ["style.setProperty('background', 'none, none red')"], "", FULL),
    ("full-rule-allmissing", None, None, "background:none, none red", FULL),
    ("full-attr-lastnamed", "background:none, none right bottom", None, "", FULL),
    ("full-set-lastnamed", None, ["style.setProperty('background', 'none, none right bottom')"], "", FULL),
    ("full-rule-lastnamed", None, None, "background:none, none right bottom", FULL),
    ("full-attr-outernamed", "background:none 1px 2px, none, none 5px 6px", None, "", FULL),
    ("full-set-outernamed", None, ["style.setProperty('background', 'none 1px 2px, none, none 5px 6px')"], "", FULL),
    ("full-rule-outernamed", None, None, "background:none 1px 2px, none, none 5px 6px", FULL),
    ("full-attr-leftright", "background:none left, none right", None, "", FULL),
    ("full-set-leftright", None, ["style.setProperty('background', 'none left, none right')"], "", FULL),
    ("full-attr-cover", "background:none, none center / cover", None, "", FULL),
    ("full-set-cover", None, ["style.setProperty('background', 'none, none center / cover')"], "", FULL),
    ("full-attr-allnamed", "background:none 1px 2px, none 3px 4px, none 5px 6px", None, "", FULL),
    ("full-set-allnamed", None, ["style.setProperty('background', 'none 1px 2px, none 3px 4px, none 5px 6px')"], "", FULL),
    ("full-attr-twomissing", "background:none, none center, none blue", None, "", FULL),
    ("full-set-twomissing", None, ["style.setProperty('background', 'none, none center, none blue')"], "", FULL),

    ("full-attr-lastnamed-cut", "background:none, none right bottom;background-image:none", None, "", FULL),
    ("full-set-lastnamed-cut", None, ["style.setProperty('background', 'none, none right bottom')",
                                      "style.setProperty('background-image', 'none')"], "", FULL),
    ("full-attr-allmissing-cut", "background:none, none red;background-image:none", None, "", FULL),
    ("full-set-allmissing-cut", None, ["style.setProperty('background', 'none, none red')",
                                       "style.setProperty('background-image', 'none')"], "", FULL),
    ("full-set-outernamed-cut", None, ["style.setProperty('background', 'none 1px 2px, none, none 5px 6px')",
                                       "style.setProperty('background-image', 'none')"], "", FULL),

    ("p2-full-attr", "background:red;background-position:left top, right bottom", None, "", P2),
    ("p2-full-set", None, ["style.setProperty('background', 'red')",
                           "style.setProperty('background-position', 'left top, right bottom')"], "", P2),
    ("p2-full-repeat-attr", "background:red;background-repeat:no-repeat, repeat-x", None, "", P2),
    ("p2-full-both-attr", "background:red;background-position:left top, right bottom;background-repeat:no-repeat", None, "", P2),
    ("p2-full-one-attr", "background:red;background-position:left top", None, "", P2),
    ("p2-csstext-roundtrip", None, ["style.setProperty('background', 'red')",
                                    "style.setProperty('background-position', 'left top, right bottom')",
                                    "style.cssText = style.cssText"], "", P2),

    ("full-rule-leftright", None, None, "background:none left, none right", FULL),
    ("full-rule-cover", None, None, "background:none, none center / cover", FULL),
    ("full-rule-twomissing", None, None, "background:none, none center, none blue", FULL),

    ("full-attr-nonest", "background:none left top, none right bottom", None, "", FULL),
    ("full-attr-trail2", "background:none center, none, none", None, "", FULL),
    ("full-attr-none2", "background:none, none", None, "", FULL),
    ("full-attr-urlred", "background:url(a.png), red", None, "", FULL),
    ("full-set-urlred", None, ["style.setProperty('background', 'url(a.png), red')"], "", FULL),
    ("pos-single-3layers", "background:none, none center, none blue;background-position:center", None, "",
     ["background-position", "background-image", "background-size", "background-repeat", "background"]),
    ("pos-two-3layers", "background:none, none center, none blue;background-position:center, left", None, "",
     ["background-position", "background-image", "background-size", "background-repeat", "background"]),
    ("pos-single-3layers-set", None, ["style.setProperty('background', 'none, none center, none blue')",
                                      "style.setProperty('background-position', 'center')"], "",
     ["background-position", "background-image", "background-size", "background-repeat", "background"]),
    ("pos-bottom-center", "background:none bottom center, none red", None, "",
     ["background-position", "background"]),
    ("pos-left-10px", "background:none left 10px, none red", None, "",
     ["background-position", "background"]),
    ("size-two-3layers", "background:none, none center, none blue;background-size:cover, contain", None, "",
     ["background-position", "background-size", "background"]),
    ("size-single-2layers", "background:none, none red;background-size:cover", None, "",
     ["background-position", "background-size", "background"]),
    ("axis-center-right", "background:none center right, none red", None, "",
     ["background-position", "background"]),
    ("axis-bottom-center", "background:none bottom center, none red", None, "",
     ["background-position", "background"]),
    ("axis-top-center", "background:none top, none red", None, "",
     ["background-position", "background"]),
]


def build(case):
    name, attr_style, ops, rule_style, props = case
    rules = '<style>#y{%s}</style>' % rule_style if rule_style else ''
    inline = ' style="%s"' % attr_style if attr_style else ''
    html = ('<!doctype html><html><head>%s%s</head><body>'
            '<div id="x"%s>t</div><div id="y">t</div></body></html>' % (BASE, rules, inline))
    target = 'y' if rule_style else 'x'
    lines = ["function OUT(s) { console.log(s); }",
             "const style = document.getElementById('%s').style;" % target]
    for op in (ops or []):
        lines.append(op.replace("style.", "style."))
    for prop in props:
        lines.append("OUT('%s | hits='+style.getPropertyValue('%s'));" % (prop, prop))
        if prop == "background":
            lines.append("OUT('cssText | hits='+style.cssText);")
        lines.append("OUT('c.%s | hits='+getComputedStyle(document.getElementById('%s')).getPropertyValue('%s'));"
                     % (prop, target, prop))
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
