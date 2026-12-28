#!/usr/bin/env python3
"""Generate adjacent intrinsic-size cases in the current directory."""
from html import escape
from pathlib import Path
import json
texts = ['host', 'wide thin', 'MMMM iii', 'AVATAR', 'office', 'éclair', '漢字漢字', 'one-two', 'a\u00a0b', 'ab\u00adcd', 'A\tB', 'word\nnext']
styles = ['', 'white-space:nowrap', 'white-space:pre', 'white-space:pre-wrap',
          'overflow-wrap:anywhere', 'word-break:break-all', 'letter-spacing:2px',
          'font-kerning:none', 'font-variant-ligatures:none', 'text-transform:uppercase']
fonts = ['font:16px/20px monospace', 'font:16px/20px serif']
widths = [0, 30, 70]
forms = ['float', 'table', 'nested', 'inline-block']
out = ['<!doctype html><meta charset="utf-8"><style>html,body{margin:0}.host{display:flow-root}table{border-spacing:2px}.after{display:block;height:2px}</style><body>']
cases=[]
for text in texts:
 for style in styles:
  for font in fonts:
   for width in widths:
    for form in forms:
     i=len(cases); cases.append([text,style,font,width,form]); s=escape(text)
     if form=='float': inner=f'<div id="x{i}" style="float:left;{style}">{s}</div>'
     elif form=='table': inner=f'<table id="t{i}"><tr><td id="x{i}" style="{style}">{s}</td></tr></table>'
     elif form=='nested': inner=f'<div id="x{i}" style="float:left;{style}"><span>{s}</span></div>'
     else: inner=f'<div id="x{i}" style="display:inline-block;{style}">{s}</div>'
     out.append(f'<div class="host" id="h{i}" style="width:{width}px;{font}">{inner}<i class="after" id="a{i}"></i></div>')
out.append('</body>')
js='''function OUT(s) { console.log(s); }
var C=@@CASES@@;
function r(n){return Math.round(n*100)/100}
for(var i=0;i<C.length;i++){
 var l='neighbor '+JSON.stringify(C[i][0])+' | '+C[i].slice(1).join(' | '),x=document.getElementById('x'+i),h=document.getElementById('h'+i);
 var b=x.getBoundingClientRect(),hb=h.getBoundingClientRect(),a=document.getElementById('a'+i).getBoundingClientRect();
 OUT(l+' | width => '+r(b.width)); OUT(l+' | height => '+r(b.height)); OUT(l+' | following top => '+r(a.top-hb.top));
 if(C[i][4]==='table') OUT(l+' | table width => '+r(document.getElementById('t'+i).getBoundingClientRect().width));
}
OUT('neighbor the end => '+C.length);
'''
Path('neighbours.html').write_text('\n'.join(out))
Path('neighbours.js').write_text(js.replace('@@CASES@@',json.dumps(cases)))
print(len(cases),'cases')
