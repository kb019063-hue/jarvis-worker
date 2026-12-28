"""Measure per-edge border colours in Chromium and in the engine.

A declaration's `border-*-color` longhands have one value each; the engine
stores a single colour field, so the last colour parsed wins for all four
edges (Phase 1210's scope note: per-edge border colours remain open).

Run from the repository root after `make -j2 all` and the reference install:

    python3 tools/computed/1262-per-edge-border-colours.py

jsdom is left out: Chromium is the reference this question asks.
"""
from pathlib import Path
import subprocess, sys, tempfile
sys.path.insert(0, 'tools/selectors')
import diff_selectors as ref

styles = [
    'border-top-color: red; border-left-color: blue',
    'border: 2px solid red; border-left-color: blue',
    'border-color: red blue',
    'border: 2px solid',
    'border-left: 3px dotted green; border-top: 1px solid red; color: orange',
    'border: 4px double red; border-bottom-color: rgb(0, 128, 0)',
]
READ = ("border-top-color border-right-color border-bottom-color "
        "border-left-color border-top-width border-left-width border-style")
cases = []
for i, style in enumerate(styles):
    html = ('<html><head><style>#x {' + style +
            '}</style></head><body><div id="x">t</div></body></html>')
    code = ("if (typeof OUT !== 'function') { window.OUT = function (s) { console.log(s); }; }\n"
            "var c = getComputedStyle(document.getElementById('x'));\n"
            "var names = '" + READ + "'.split(' ');\n"
            "names.forEach(function (p) { OUT(p + ' | hits=' + c.getPropertyValue(p)); });\n"
            "OUT('inline-style | hits=' + document.getElementById('x').style.cssText);\n")
    cases.append({'name': str(i), 'html': html, 'code': code})

b = ref.run_chromium(cases, 'build/reference', 40)

# The engine reads the page from a file:// path: nothing here resolves a url()
# against the page's address, and its HTTP loader refused the local server.
with tempfile.TemporaryDirectory() as tmp:
    for i, item in enumerate(cases):
        page = Path(tmp) / f'case{i}.html'
        page.write_text(item['html'], encoding='utf-8')
        script = Path(tmp) / f'{i}.js'
        script.write_text(item['code'], encoding='utf-8')
        done = subprocess.run(['build/litebird', '--run-script', str(script),
                               page.resolve().as_uri()],
                              capture_output=True, timeout=40)
        _order, answers, _canary = ref.parse_output(done.stdout.decode('utf-8', 'replace'))
        e = ref.Answer(answers=answers, error=done.stderr.decode('utf-8', 'replace').strip())
        print('\n', i, styles[i])
        print('  C', b[str(i)].answers, b[str(i)].error)
        print('  E', e.answers, e.error)
