#!/usr/bin/env python3
"""Generate varied word boundaries and cascade contexts for the width probe."""
from html import escape
from pathlib import Path
import json
texts=['a-b', 'a--b', 'a-1', '12-34', 'x/y', 'hi.world', 'foo_bar', 'left—right',
       'a\u00adbc', 'zero\u200bwidth', '漢字', 'a\u0301b', 'x😀y', 'a\u00a0b', 'AV AV',
       'foo  bar', 'w', '','MMMM iii']
styles=['', 'white-space:nowrap', 'white-space:pre', 'overflow-wrap:anywhere',
        'word-break:break-all', 'overflow-wrap:break-word',
        'overflow-wrap:anywhere;overflow-wrap:normal',
        'word-break:break-all;word-break:normal']
fonts=['font:16px/20px monospace','font:16px/20px serif']
widths=[0,30,70]
forms=['float','table','nested']
cases=[]; out=['<!doctype html><meta charset="utf-8"><style>html,body{margin:0}.h{display:flow-root}table{border-spacing:2px}</style><body>']
for text in texts:
 for style in styles:
  for font in fonts:
   for width in widths:
    for form in forms:
     i=len(cases);cases.append([text,style,font,width,form]); s=escape(text)
     if form=='float': content=f'<div id="x{i}" style="float:left">{s}</div>'
     elif form=='nested': content=f'<div id="x{i}" style="float:left"><span>{s}</span></div>'
     else: content=f'<table id="t{i}"><tr><td id="x{i}">{s}</td></tr></table>'
     out.append(f'<div class="h" id="h{i}" style="width:{width}px;{font};{style}">{content}<div id="a{i}" style="height:2px"></div></div>')
out.append('</body>')
js='''function OUT(s) { console.log(s); }
var C=@@CASES@@; function r(x){return Math.round(x*100)/100}
for(var i=0;i<C.length;i++){
 var l='context '+JSON.stringify(C[i][0])+' | '+C[i].slice(1).join(' | '),x=document.getElementById('x'+i),h=document.getElementById('h'+i);
 var b=x.getBoundingClientRect(), hb=h.getBoundingClientRect(),a=document.getElementById('a'+i).getBoundingClientRect();
 OUT(l+' | width => '+r(b.width)); OUT(l+' | height => '+r(b.height)); OUT(l+' | following top => '+r(a.top-hb.top));
 if(C[i][4]==='table') OUT(l+' | table width => '+r(document.getElementById('t'+i).getBoundingClientRect().width));
} OUT('context the end => '+C.length);
'''
Path('contexts.html').write_text('\n'.join(out));Path('contexts.js').write_text(js.replace('@@CASES@@',json.dumps(cases)))
print(len(cases),'cases')
