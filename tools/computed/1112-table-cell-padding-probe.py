#!/usr/bin/env python3
"""Generate table-cell UA padding and neighbouring cascade/layout controls."""
from html import escape
from pathlib import Path
import json

layouts = [
 ('separate', 'border-collapse:separate;border-spacing:2px', ''),
 ('no-spacing', 'border-collapse:separate;border-spacing:0', ''),
 ('large-spacing', 'border-collapse:separate;border-spacing:8px', ''),
 ('collapsed', 'border-collapse:collapse', ''),
 ('cellpadding-0', '', 'cellpadding="0"'),
 ('cellpadding-4', '', 'cellpadding="4"'),
 ('cellpadding-bad', '', 'cellpadding="bad"'),
 ('cellpadding-empty', '', 'cellpadding=""'),
 ('cellpadding-neg', '', 'cellpadding="-3"'),
 ('cellpadding-decimal', '', 'cellpadding="2.5"'),
 ('cellpadding-unit', '', 'cellpadding="5px"'),
 ('table-border', 'border-collapse:collapse;border:4px solid', ''),
]
decls = ['', 'padding:0', 'padding:3px', 'padding:2px 4px 6px 8px',
         'padding-left:0', 'padding:initial', 'padding:revert',
         'padding:inherit', 'all:unset', 'display:block', 'display:none',
         'box-sizing:border-box;width:40px;height:24px', 'border:2px solid black',
         'border:1px solid black', 'border:3px solid black', 'border:4px solid black',
         'border-left:3px solid black', 'padding:0;border:2px solid',
         'padding:2px;border:3px solid', 'width:40px', 'width:40px;border:2px solid',
         'box-sizing:border-box;width:20px;border:2px solid', 'padding-block-start:3px',
         'padding:0 !important', 'padding:revert-layer', 'padding:unset']
tags=['td','th']
html=['<!doctype html><html><head><style>html,body{margin:0} .case{font:10px/12px monospace} table{margin:0} .child{display:block;width:20px;height:10px}</style></head><body>']
cases=[]
for tag in tags:
 for lname,table_style,attrs in layouts:
  for d in decls:
   n=len(cases); cases.append([tag,lname,d])
   html.append(f'<div class="case" id="h{n}"><table id="t{n}" {attrs} style="{table_style}"><tbody><tr><{tag} id="e{n}" style="{escape(d,quote=True)}"><i id="c{n}" class="child"></i></{tag}></tr></tbody></table></div>')
html.append('</body></html>')
js=r'''function OUT(s) { console.log(s); }
var C=@@CASES@@, props=['padding-top','padding-right','padding-bottom','padding-left','display','box-sizing','border-collapse','border-spacing'];
function coords(e) { var r=e.getBoundingClientRect(); return [r.width,r.height].map(function(n){return Math.round(n*100)/100}).join(','); }
for(var i=0;i<C.length;i++) {
 var a=C[i],e=document.getElementById('e'+i),t=document.getElementById('t'+i),h=document.getElementById('h'+i),c=document.getElementById('c'+i),s=getComputedStyle(e), label='cell '+a.join(' | ');
 for(var j=0;j<props.length;j++) OUT(label+' | '+props[j]+' => '+s.getPropertyValue(props[j]));
 OUT(label+' | cell size => '+coords(e));
 var er=e.getBoundingClientRect(),tr=t.getBoundingClientRect(),cr=c.getBoundingClientRect();
 function p(n){return Math.round(n*100)/100}
 OUT(label+' | cell position => '+p(er.left-tr.left)+','+p(er.top-tr.top));
 OUT(label+' | child position => '+p(cr.left-er.left)+','+p(cr.top-er.top));
 OUT(label+' | child size => '+coords(c));
 OUT(label+' | table size => '+coords(t));
 OUT(label+' | host height => '+coords(h).split(',')[1]);
 OUT(label+' | inline text => '+e.style.cssText);
}
OUT('cell the end => reached');
'''
Path('cells.html').write_text('\n'.join(html))
Path('cells.js').write_text(js.replace('@@CASES@@',json.dumps(cases)))
print(len(cases),'cases')
