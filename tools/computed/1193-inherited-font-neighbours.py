#!/usr/bin/env python3
"""Generate inherited-font cascade neighbours in the current directory."""
from html import escape
from pathlib import Path
import json

parents = ['font:italic bold 18px/27px serif', 'font:20px/1.5 monospace;font-kerning:none;font-variant-ligatures:none',
           'font:14px/24px sans-serif;font-weight:300']
rules = ['font-weight:700;font-weight:inherit', 'font-style:normal;font-style:inherit',
         'font-size:30px;font-size:inherit', 'font-family:serif;font-family:inherit',
         'line-height:40px;line-height:inherit', 'font-kerning:normal;font-kerning:inherit',
         'font-variant-ligatures:normal;font-variant-ligatures:inherit',
         'font:inherit;font-weight:normal', 'font:inherit;font-style:normal',
         'font:inherit;line-height:2', 'font:inherit;font-size:150%',
         'font:inherit;font-size:12px!important', 'font:inherit!important;font-size:12px',
         'font:unset', 'font:initial', 'font:revert', 'font-size:unset',
         'font-size:initial', 'font-family:unset', 'line-height:unset',
         'font-style:unset', 'font-weight:unset', 'font:18px/24px monospace']
cases = []
html = ['<!doctype html><html><head><meta charset="utf-8"><style>html,body{margin:0}button{border:0;padding:0;margin:0}</style></head><body>']
for parent in parents:
    for tag in ['button', 'span', 'div']:
        for rule in rules:
            for door in ['inline', 'sheet']:
                i = len(cases)
                cases.append([parent, tag, rule, door])
                if door == 'sheet':
                    html.append(f'<style>#x{i}{{{rule}}}</style>')
                attr = f' style="{escape(rule, quote=True)}"' if door == 'inline' else ''
                html.append(f'<div id="p{i}" style="width:300px;{parent}"><{tag} id="x{i}"{attr}>office AV</{tag}></div>')
html.append('</body></html>')
js = r'''function OUT(s) { console.log(s); }
var C=@@CASES@@;
function r(n){return Math.round(n*100)/100}
for(var i=0;i<C.length;i++){
  var l='case '+i+' '+C[i].join(' | '),x=document.getElementById('x'+i),p=document.getElementById('p'+i);
  var b=x.getBoundingClientRect(), pb=p.getBoundingClientRect(),s=getComputedStyle(x);
  OUT(l+' | width => '+r(b.width)); OUT(l+' | height => '+r(b.height)); OUT(l+' | top => '+r(b.top-pb.top));
  OUT(l+' | size => '+s.fontSize); OUT(l+' | line-height => '+s.lineHeight); OUT(l+' | family => '+s.fontFamily);
  OUT(l+' | weight => '+s.fontWeight); OUT(l+' | style => '+s.fontStyle); OUT(l+' | kerning => '+s.fontKerning);
  OUT(l+' | ligatures => '+s.fontVariantLigatures);
}
OUT('cases => '+C.length);
'''
Path('neighbours.html').write_text('\n'.join(html))
Path('neighbours.js').write_text(js.replace('@@CASES@@', json.dumps(cases)))
print(len(cases), 'cases')
