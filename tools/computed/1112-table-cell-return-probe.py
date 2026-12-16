#!/usr/bin/env python3
"""Generate variable and fractional-border controls for the Phase 1112 return."""
from html import escape
from pathlib import Path
import json

cases=[]
html=['<!doctype html><style>html,body{margin:0}table{margin:0}.inner{display:block;width:20px;height:10px}</style>']
values=['var(--missing)', 'var(--missing, 0px)', 'var(--missing, 3px)',
        'var(--missing) 3px', 'calc(var(--missing) + 2px)',
        'var(--defined)', 'var(--nested, 4px)', 'var(--defined, 3px)',
        '0', '3px', 'revert', 'revert-layer']
for tag in ['td','th']:
 for attr in ['', 'cellpadding="0"', 'cellpadding="5"']:
  for prop in ['padding','padding-left','padding-top']:
   for value in values:
    for mode in ['inline','rule']:
     i=len(cases); label=['var',tag,attr,prop,value,mode]; cases.append(label)
     decl=f'{prop}:{value}'
     html.append(f'<style>#e{i}{{--defined:6px;--nested:var(--absent);{decl if mode == "rule" else ""}}}</style><table id="t{i}" {attr}><tr><{tag} id="e{i}" style="{escape(decl if mode == "inline" else "",quote=True)}"><i id="c{i}" class="inner"></i></{tag}></tr></table>')
for collapse in ['collapse','separate']:
 for bw in ['0','0.1px','0.5px','0.9px','1px','1.5px','1.9px','2px','2.5px','3px','5px']:
  for attr in ['', 'cellpadding="0"','cellpadding="4"']:
   for mode in ['cell','table','both']:
    i=len(cases);cases.append(['border',collapse,bw,attr,mode]);tb=f'border:{bw} solid' if mode != 'cell' else '';cb=f'border:{bw} solid' if mode != 'table' else ''
    html.append(f'<table id="t{i}" {attr} style="border-collapse:{collapse};{tb}"><tr><td id="e{i}" style="{cb}"><i id="c{i}" class="inner"></i></td><td style="border:1px solid"><i class="inner"></i></td></tr></table>')
js='''function OUT(s) { console.log(s); }
var C=@@CASES@@;function n(x){return Math.round(x*100)/100} function size(r){return n(r.width)+','+n(r.height)}
for(var i=0;i<C.length;i++){var e=document.getElementById('e'+i), t=document.getElementById('t'+i), c=document.getElementById('c'+i),s=getComputedStyle(e),r=e.getBoundingClientRect(),q=t.getBoundingClientRect(),z=c.getBoundingClientRect(),p='return '+C[i].join(' | ');for(var j=0;j<4;j++){var x=['padding-top','padding-right','padding-bottom','padding-left'][j];OUT(p+' | '+x+' => '+s.getPropertyValue(x))}OUT(p+' | cell size => '+size(r));OUT(p+' | table size => '+size(q));OUT(p+' | cell position => '+n(r.left-q.left)+','+n(r.top-q.top));OUT(p+' | child position => '+n(z.left-r.left)+','+n(z.top-r.top));}
OUT('return the end => reached');
'''
Path('return.html').write_text('\n'.join(html));Path('return.js').write_text(js.replace('@@CASES@@',json.dumps(cases)));print(len(cases),'cases')
