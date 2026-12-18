#!/usr/bin/env python3
"""Generate relative-size cascade controls in the current directory."""
from html import escape
from pathlib import Path
import json
parents = ['font:10px/20px monospace', 'font:16px/24px serif', 'font:24px/30px sans-serif']
resets = ['font:inherit', 'font:12px/20px monospace', 'all:unset', 'all:initial', 'all:inherit']
sizes = ['150%', '0.8em', 'larger', 'smaller', '12px', 'inherit', '15px', '24px', '36px']
cases = []
html = ['<!doctype html><html><head><meta charset="utf-8"><style>html,body{margin:0}button{border:0;padding:0;margin:0}</style></head><body>']
for parent in parents:
    for tag in ['button', 'div', 'span']:
        for reset in resets:
            for size in sizes:
                for order in ['before', 'after']:
                    rule = reset+';font-size:'+size if order == 'after' else 'font-size:'+size+';'+reset
                    i = len(cases)
                    cases.append([parent, tag, reset, size, order])
                    html.append(f'<div id="p{i}" style="width:300px;{parent}"><{tag} id="x{i}" style="{escape(rule, quote=True)}">host</{tag}></div>')
html.append('</body></html>')
js = r'''function OUT(s) { console.log(s); }
var C=@@CASES@@;
function r(n){return Math.round(n*100)/100}
for(var i=0;i<C.length;i++){
 var l='case '+i+' '+C[i].join(' | '),x=document.getElementById('x'+i),p=document.getElementById('p'+i), b=x.getBoundingClientRect(),pb=p.getBoundingClientRect(),s=getComputedStyle(x);
 OUT(l+' | width => '+r(b.width)); OUT(l+' | height => '+r(b.height)); OUT(l+' | top => '+r(b.top-pb.top));
 OUT(l+' | size => '+s.fontSize); OUT(l+' | line-height => '+s.lineHeight); OUT(l+' | family => '+s.fontFamily);
}
OUT('cases => '+C.length);
'''
Path('relative.html').write_text('\n'.join(html))
Path('relative.js').write_text(js.replace('@@CASES@@', json.dumps(cases)))
print(len(cases), 'cases')
