#!/usr/bin/env python3
"""Generate browser and layout comparisons for generated white-space lines."""
from pathlib import Path
import json

texts = ['a\nb', 'a\n', '\na', '\n', '\n\n', 'a\n\nb', 'a  b\nc  d',
         'a b c d\ne f g h', '  \n  ', 'a\tb\nc\td', 'ab cd', '']
whitespaces = ['normal', 'nowrap', 'pre', 'pre-wrap', 'pre-line']
widths = ['auto', '20px', '50px', '200px']
displays = ['block', 'inline-block']

def css_string(text):
    return '"' + ''.join('\\a ' if c == '\n' else '\\9 ' if c == '\t' else c for c in text) + '"'

cases = []
css = ['body{margin:0}.host{width:200px;font:10px/12px monospace;margin:0;padding:0}']
html = []
for text in texts:
    for ws in whitespaces:
        for width in widths:
            for display in displays:
                for pseudo in ('before', 'after'):
                    i = len(cases)
                    cases.append([repr(text), ws, width, display, pseudo])
                    css.append(f'#x{i}::{pseudo}{{content:{css_string(text)};display:{display};white-space:{ws};width:{width};padding:0;border:0;margin:0}}')
                    html.append(f'<div class="host" id="x{i}"></div>')
js = r'''function OUT(s) { console.log(s); }
var cases=CASES;
function r(n){return Math.round(n*100)/100}
for(var i=0;i<cases.length;i++){
 var e=document.getElementById('x'+i), s=getComputedStyle(e,'::'+cases[i][4]), label='case '+i+' '+cases[i].join(' | ');
 OUT(label+' | height => '+s.height);
 OUT(label+' | width => '+s.width);
 OUT(label+' | host height => '+r(e.getBoundingClientRect().height));
}
OUT('cases => '+cases.length);
'''.replace('CASES', json.dumps(cases))
Path('preline.html').write_text('<!doctype html><style>' + '\n'.join(css) + '</style>' + '\n'.join(html))
Path('preline.js').write_text(js)
Path('attr.html').write_text('''<!doctype html><style>.host{font:10px/12px monospace;white-space:pre-line;width:200px}.host::before{content:attr(data-text);display:block}</style><div class=host id=x></div>''')
Path('attr.js').write_text(r'''function OUT(s) { console.log(s); }
var e=document.getElementById('x');
for (var i=0;i<4;i++) {e.setAttribute('data-text',['a\nb','\n','a\n\nb','a\n'][i]); OUT('height '+i+' => '+getComputedStyle(e,'::before').height);}
''')
print(len(cases), 'cases plus 4 dynamic attr readings')
