"""Measure box-shorthand group validation in Chromium and in the engine.

`margin`, `padding`, `border-width`, `border-style` and `inset` are
`<value>{1,4}` and `border` is `<'line-width> || <'line-style'> || <color>`
-- each one declaration, so a component the grammar refuses invalidates it
whole (CSS Syntax 3 §4.1.4) and a CSS-wide keyword is the whole value,
never one side beside another (CSS Cascade 5 §2). The engine's split used
to keep whichever components parsed, on the rule and on the style object
(Finding 1382). This probe reads the computed longhands, the rule's
`cssText` and the style-attribute read-back from both engines: they must
agree, and for the invalid declarations both must answer what Chromium 158
does -- nothing kept beside the parts that parsed.

Run from the repository root after `make -j2 all` and the reference install:

    python3 tools/computed/1382-box-shorthand-groups.py

jsdom is left out: Chromium is the reference this question asks.
"""
from pathlib import Path
import subprocess, sys, tempfile
sys.path.insert(0, 'tools/selectors')
import diff_selectors as ref

styles = [
    'margin: 1px red',
    'margin: 1px inherit',
    'margin: 1px 2px 3px 4px 5px',
    'padding: 1px red',
    'padding: 1px inherit',
    'border-width: 1px nonsense',
    'border-width: thin inherit',
    'border-style: solid dashed bogus',
    'border-style: solid inherit',
    'inset: 1px red',
    'inset: 5px inherit',
    'border: 1px solid red 2px',
    'border: 1px 2px solid red',
    'border: 1px solid inherit',
    'border: none solid',
    # Controls: the valid forms and the lone CSS-wide keyword (row 3 --
    # a sole keyword stays valid and keeps splitting).
    'margin: 1px 2px',
    'border: 2px solid red',
    'inset: 5px 6px',
    'margin: inherit',
    'padding: inherit',
]
READ = ('margin-top margin-right margin-bottom margin-left '
        'padding-top padding-right padding-bottom padding-left '
        'border-top-width border-right-width border-bottom-width border-left-width '
        'border-top-style border-right-style border-bottom-style border-left-style '
        'top right bottom left')
cases = []
for i, style in enumerate(styles):
    html = ('<html><head><style>#x { ' + style +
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
differ = 0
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
        same = (b[str(i)].answers == e.answers and b[str(i)].error == e.error)
        if not same:
            differ += 1
        print(('ok   ' if same else 'DIFF '), i, styles[i])
        if not same:
            print('  C', b[str(i)].answers, b[str(i)].error)
            print('  E', e.answers, e.error)
print(f'{len(cases) - differ}/{len(cases)} cases agree with Chromium')
sys.exit(1 if differ else 0)
