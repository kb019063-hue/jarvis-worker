"""Probe stylesheet media mutation in Litebird, jsdom and Chromium.

Run after `make diff-rules` has installed the two references. Every case gets
its own document; answers are read before any computed-style cascade runs.
"""
from pathlib import Path
import sys
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "selectors"))
import diff_selectors as ref

CASES = [
    ("set", "s.setAttribute('media','print');"),
    ("remove", "s.removeAttribute('media');"),
    ("same", "l.mediaText='print'; s.setAttribute('media','screen');"),
    ("reflected-same", "l.mediaText='print'; s.media='screen';"),
    ("remove-absent", "s.removeAttribute('media'); l.mediaText='print'; s.removeAttribute('media');"),
    ("other-attribute", "l.mediaText='print'; s.setAttribute('title','x');"),
    ("attr-node", "l.mediaText='print'; s.getAttributeNode('media').value='screen';"),
    ("twice-no-read", "s.setAttribute('media','print'); s.setAttribute('media','screen');"),
    ("set-ns-null", "l.mediaText='print'; s.setAttributeNS(null,'media','screen');"),
    ("foreign-ns", "l.mediaText='print'; s.setAttributeNS('urn:x','x:media','screen');"),
    ("list-after-attribute", "s.setAttribute('media','print'); l.appendMedium('screen');"),
    ("detached", "s.remove(); l.mediaText='print'; s.setAttribute('media','screen');"),
]

cases = []
for name, action in CASES:
    code = "function OUT(s) { console.log(s); }\n" + """
var s = document.getElementById('s');
var sheet = s.sheet; var l = sheet.media;
ACTION
function out(key, value) { OUT(key + ' | hits=' + String(value)); }
out('text', l.mediaText); out('length', l.length); out('item0', l.item(0));
out('string', String(l)); out('attribute', s.getAttribute('media'));
out('color', getComputedStyle(document.getElementById('target')).color);
""".replace("ACTION", action)
    cases.append({"name": name, "html": "<!doctype html><style id='s' media='screen'>#target{color:rgb(13,14,15)}</style><div id='target'></div>", "code": code})

jsdom = ref.run_jsdom(cases, Path('build/jsdom'), 2, 40)
chromium = ref.run_chromium(cases, 'build/reference', 40)
with tempfile.TemporaryDirectory() as work:
    for case in cases:
        name = case['name']
        engine = ref.run_engine('build/litebird', case, Path(work), 40)
        print('\n' + name)
        for label, answer in [('jsdom', jsdom[name]), ('chromium', chromium[name]), ('engine', engine)]:
            print(label, answer.answers, answer.error)
