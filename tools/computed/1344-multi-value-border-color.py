"""Measure multi-value `border-color` reads in Chromium and in the engine.

`border-color` is `<color>{1,4}` (CSS Backgrounds 3 §2.1) and one
declaration: an invalid value invalidates it whole (CSS Syntax 3 §4.1.4).
The engine's one-to-four split used to colour whichever of the first four
tokens parsed, so `red 5px` left `border-top-color` red in the style
object beside `currentcolor`, a CSS-wide keyword beside a colour split,
and a fifth value was dropped (Finding 1344). This probe reads the four
longhands and the rule's `cssText` back from both engines: they must
agree, and for the invalid declarations both must answer what Chromium
158 does -- `currentcolor` everywhere, nothing kept beside a keyword.

Run from the repository root after `make -j2 all` and the reference install:

    python3 tools/computed/1344-multi-value-border-color.py

jsdom is left out: Chromium is the reference this question asks.
"""
from pathlib import Path
import subprocess, sys, tempfile
sys.path.insert(0, 'tools/selectors')
import diff_selectors as ref

styles = [
    'border-color: red 5px',
    'border-color: red green blue yellow black',
    'border-color: blue; border-color: red 5px',
    'border-color: red inherit',
    'border-color: inherit',
    'border-color: red currentcolor blue green',
    'border-color: red green notacolor',
    'border-color: initial',
]
READ = ("border-top-color border-right-color border-bottom-color border-left-color")
cases = []
for i, style in enumerate(styles):
    html = ('<html><head><style>#x { color: #336699; ' + style +
            '}</style></head><body><div id="x">t</div></body></html>')
    code = ("if (typeof OUT !== 'function') { window.OUT = function (s) { console.log(s); }; }\n"
            "var c = getComputedStyle(document.getElementById('x'));\n"
            "var names = '" + READ + "'.split(' ');\n"
            "names.forEach(function (p) { OUT(p + ' | hits=' + c.getPropertyValue(p)); });\n"
            "var rule = document.styleSheets[0].cssRules[0].style;\n"
            "OUT('rule | hits=' + rule.cssText);\n"
            "document.getElementById('x').style.cssText = '" + style + "';\n"
            "OUT('inline | hits=' + document.getElementById('x').style.cssText);\n")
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
