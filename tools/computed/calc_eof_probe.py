"""Compare calculation values at CSS end-of-input in three engines.

Run after `make diff-values` installs jsdom and Chromium. Every case is a
fresh page; each value is written separately through setProperty and cssText.
"""
import json
from pathlib import Path
import sys
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "selectors"))
import diff_selectors as ref

VALUES = [
    ("width", "calc(1px"), ("width", "calc(1px + 2px"),
    ("width", "calc(1px + 2em"), ("width", "calc(100% - 2px"),
    ("width", "calc(calc(1px"), ("width", "calc((1px"),
    ("width", "calc(1px +"), ("width", "calc("),
    ("width", "calc(banana"), ("width", "calc(5"),
    ("width", "calc(1px))"), ("width", "calc(1px; color:red"),
    ("width", "calc(1px /* comment */"), ("width", "calc(1px \\"),
    ("width", "calc(1px)"), ("width", "calc(1px + 2px)"),
    ("margin-left", "calc(1px"), ("opacity", "calc(.5"),
    ("width", "min(1px"), ("width", "var(--x"),
    ("width", "calc(1px + 2px !important"),
    ("width", r"calc(1px + \28 2px"),
    ("width", "calc(1/**/px"), ("width", "calc(1px/**/+ 2px"),
    ("width", "calc(1px /* unfinished"),
    ("width", "calc(1px + (2px)"),
]

cases = []
for index, (prop, value) in enumerate(VALUES):
    p, v = json.dumps(prop), json.dumps(value)
    code = "function OUT(s) { console.log(s); }\n" + """
var a = document.createElement('div'), b = document.createElement('div');
function out(k, v) { OUT(k + ' | hits=' + String(v)); }
a.style.setProperty(PROP, VALUE);
out('set-value', a.style.getPropertyValue(PROP)); out('set-css', a.style.cssText);
out('set-length', a.style.length); out('set-priority', a.style.getPropertyPriority(PROP));
b.style.cssText = PROP + ': ' + VALUE;
out('text-value', b.style.getPropertyValue(PROP)); out('text-css', b.style.cssText);
""".replace("PROP", p).replace("VALUE", v)
    cases.append({"name": f"case-{index:02}", "html": "<!doctype html><div></div>", "code": code})

jsdom = ref.run_jsdom(cases, Path('build/jsdom'), 2, 40)
chromium = ref.run_chromium(cases, 'build/reference', 40)
with tempfile.TemporaryDirectory() as work:
    for case, (prop, value) in zip(cases, VALUES):
        name = case['name']
        engine = ref.run_engine('build/litebird', case, Path(work), 40)
        print('\n' + name, prop, repr(value))
        for label, answer in [('jsdom', jsdom[name]), ('chromium', chromium[name]), ('engine', engine)]:
            print(label, answer.answers, answer.error)
