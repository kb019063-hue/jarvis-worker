#!/usr/bin/env python3
"""Generate a static font-inheritance trial in the current directory."""
from html import escape
from pathlib import Path
import json

parents = ['font:16px/20px monospace', 'font:20px/30px serif',
           'font:italic bold 18px/27px sans-serif', 'font:12px/1.5 monospace']
tags = ['button', 'span', 'div', 'input']
rules = ['font:inherit', 'font:unset', 'font-family:inherit;font-size:inherit;line-height:inherit',
         'font:inherit;font-size:12px', 'font-size:12px;font:inherit',
         'font:inherit;font-family:serif', 'font-family:serif;font:inherit',
         'font:inherit!important;font-size:12px', 'font:16px/20px monospace',
         'font-size:inherit', 'line-height:inherit', 'font-family:inherit',
         'font-style:inherit;font-weight:inherit', 'font:inherit;line-height:normal', '']
html = ['<!doctype html><html><head><meta charset="utf-8"><style>html,body{margin:0} .host{width:320px} .child{padding:0;border:0;margin:0}</style>']
cases = []
for font in parents:
    for tag in tags:
        for rule in rules:
            for door in ('style', 'rule'):
                i = len(cases)
                cases.append([font, tag, rule, door])
                if door == 'rule':
                    html.append(f'<style>#x{i}{{{rule}}}</style>')
                attrs = f'id="x{i}" class="child"'
                if door == 'style':
                    attrs += f' style="{escape(rule, quote=True)}"'
                content = f'<input {attrs} value="host">' if tag == 'input' else f'<{tag} {attrs}>host</{tag}>'
                html.append(f'<div class="host" id="h{i}" style="{font}">{content}</div>')
html.append('</head><body></body></html>')
# Close head before the test hosts: HTML recovery otherwise relocates style rules.
html[0] += '</head><body>'
html[-1] = '</body></html>'
js = r'''function OUT(s) { console.log(s); }
var C=@@CASES@@;
function r(n){return Math.round(n*100)/100}
for(var i=0;i<C.length;i++){
  var label='case '+i+' '+C[i].join(' | '), x=document.getElementById('x'+i), h=document.getElementById('h'+i);
  var b=x.getBoundingClientRect(), hb=h.getBoundingClientRect(), s=getComputedStyle(x);
  OUT(label+' | width => '+r(b.width));
  OUT(label+' | height => '+r(b.height));
  OUT(label+' | top => '+r(b.top-hb.top));
  OUT(label+' | computed font-size => '+s.fontSize);
  OUT(label+' | computed line-height => '+s.lineHeight);
  OUT(label+' | computed family => '+s.fontFamily);
  OUT(label+' | computed style => '+s.fontStyle);
  OUT(label+' | computed weight => '+s.fontWeight);
}
OUT('cases => '+C.length);
'''
Path('fonts.html').write_text('\n'.join(html))
Path('fonts.js').write_text(js.replace('@@CASES@@', json.dumps(cases)))
print(len(cases), 'cases')
