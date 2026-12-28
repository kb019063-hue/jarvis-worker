#!/usr/bin/env python3
"""Generate intrinsic-width controls: python3 .../1164-min-content-words.py."""
from html import escape
from pathlib import Path
import json

texts = ['host', 'MMMM', 'iiii', 'Hello world', 'AVATAR', 'office', 'one two three',
         'éclair', '漢字漢字', 'مرحبا', '😀😀', 'a\u00a0b', 'one-two', 'test\nword',
         '1234567890', '']
fonts = ['font:16px/20px monospace', 'font:16px/20px serif',
         'font:italic bold 18px/24px sans-serif', 'font:10px/12px monospace']
widths = [0, 30, 100]
kinds = ['float', 'table', 'inline-block', 'flex']
out = ['<!doctype html><html><head><meta charset="utf-8"><style>html,body{margin:0}.host{display:flow-root} table{border-spacing:2px} .after{display:block;height:2px}</style></head><body>']
cases = []
for text in texts:
    for font in fonts:
        for width in widths:
            for kind in kinds:
                i = len(cases)
                cases.append([text, font, width, kind])
                content = escape(text)
                if kind == 'float':
                    inner = f'<div id="x{i}" style="float:left">{content}</div>'
                elif kind == 'table':
                    inner = f'<table id="t{i}"><tr><td id="x{i}">{content}</td></tr></table>'
                elif kind == 'inline-block':
                    inner = f'<div id="x{i}" style="display:inline-block">{content}</div>'
                else:
                    inner = f'<div style="display:flex"><div id="x{i}" style="flex:0 1 auto">{content}</div></div>'
                out.append(f'<div class="host" id="h{i}" style="width:{width}px;{font}">{inner}<i class="after" id="a{i}"></i></div>')
out.append('</body></html>')
js = r'''function OUT(s) { console.log(s); }
var C=@@CASES@@;
function r(n){return Math.round(n*100)/100}
for(var i=0;i<C.length;i++){
  var l='word '+JSON.stringify(C[i][0])+' | '+C[i].slice(1).join(' | '),x=document.getElementById('x'+i),h=document.getElementById('h'+i);
  var b=x.getBoundingClientRect(),hb=h.getBoundingClientRect(),a=document.getElementById('a'+i).getBoundingClientRect();
  OUT(l+' | width => '+r(b.width));
  OUT(l+' | height => '+r(b.height));
  OUT(l+' | following top => '+r(a.top-hb.top));
  if(C[i][3]==='table') OUT(l+' | table width => '+r(document.getElementById('t'+i).getBoundingClientRect().width));
}
OUT('word the end => '+C.length);
'''
Path('words.html').write_text('\n'.join(out))
Path('words.js').write_text(js.replace('@@CASES@@', json.dumps(cases, ensure_ascii=True)))
print(len(cases), 'cases')
