#!/usr/bin/env python3
"""Generate a font-wide-keyword browser trial in the working directory."""
from html import escape
from pathlib import Path
import json

parents = ['font:italic bold 18px/27px serif', 'font:20px/1.5 monospace',
           'font:14px/24px sans-serif;font-weight:300']
tags = ['button', 'div', 'span', 'h1']
rules = ['font:initial', 'font:revert', 'font:inherit', 'font:unset',
         'font:revert-layer', 'font:initial;font-size:12px',
         'font-size:12px;font:initial', 'font:revert;font-size:12px',
         'font-size:12px;font:revert', 'font:initial!important;font-size:12px',
         'font:revert!important;font-size:12px', 'font:initial;font-weight:700',
         'font:revert;font-style:italic', 'font:initial;line-height:25px',
         'font:revert;font-family:monospace', '--f:initial;font:var(--f)',
         '--f:revert;font:var(--f)', 'font:16px/20px monospace', '',
         'font:inherit;font-style:italic', 'font:inherit;font-family:monospace',
         'font:var(--missing,initial)', 'font:var(--missing,revert)']
cases = []
html = ['<!doctype html><html><head><meta charset="utf-8"><style>html,body{margin:0} button{border:0;padding:0;margin:0} h1{margin:0}</style></head><body>']
for parent in parents:
    for tag in tags:
        for rule in rules:
            for door in ['inline', 'sheet', 'setProperty']:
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
 var x=document.getElementById('x'+i);
 if(C[i][3]==='setProperty'){
   var decls=C[i][2].split(';');
   for(var k=0;k<decls.length;k++){
     var colon=decls[k].indexOf(':'); if(colon<0) continue;
     var key=decls[k].slice(0,colon),value=decls[k].slice(colon+1),important=value.indexOf('!important')>=0;
     if(important) value=value.replace('!important','');
     x.style.setProperty(key,value,important?'important':'');
   }
 }
}
for(var i=0;i<C.length;i++){
 var l='case '+i+' '+C[i].join(' | '),x=document.getElementById('x'+i),p=document.getElementById('p'+i), b=x.getBoundingClientRect(),pb=p.getBoundingClientRect(),s=getComputedStyle(x);
 OUT(l+' | width => '+r(b.width)); OUT(l+' | height => '+r(b.height)); OUT(l+' | top => '+r(b.top-pb.top));
 OUT(l+' | size => '+s.fontSize); OUT(l+' | line-height => '+s.lineHeight); OUT(l+' | family => '+s.fontFamily);
 OUT(l+' | weight => '+s.fontWeight); OUT(l+' | style => '+s.fontStyle); OUT(l+' | kerning => '+s.fontKerning);
 OUT(l+' | ligatures => '+s.fontVariantLigatures);
}
OUT('cases => '+C.length);
'''
Path('wide.html').write_text('\n'.join(html))
Path('wide.js').write_text(js.replace('@@CASES@@', json.dumps(cases)))
print(len(cases), 'cases')
