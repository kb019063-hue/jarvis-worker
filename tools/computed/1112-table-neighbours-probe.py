#!/usr/bin/env python3
"""Generate multi-cell, nested-table and non-cell controls for Phase 1112."""
from pathlib import Path
import json

cases=[]
html=['<!doctype html><style>body{margin:0} .wrap{font:10px/12px monospace} .box{display:block;width:20px;height:10px} table{margin:0}</style>']
for collapse in ['separate','collapse']:
 for border in [0,1,2,3,4]:
  for spec in ['', 'width:80px', 'width:80px;table-layout:fixed', 'direction:rtl']:
   for pads in ['', 'cellpadding="0"', 'cellpadding="4"']:
    i=len(cases); cases.append([collapse,str(border),spec,pads])
    html.append(f'<div class="wrap" id="h{i}"><table id="t{i}" {pads} style="border-collapse:{collapse};border-spacing:2px;{spec}"><tbody><tr><td id="a{i}" style="border:{border}px solid;width:20px;box-sizing:border-box"><i class="box"></i></td><th id="b{i}" style="border:{border}px solid;padding-left:3px"><i class="box"></i></th></tr><tr><td id="c{i}" colspan="2" style="border:{border}px solid"><i class="box"></i></td></tr></tbody></table></div>')
js='''function OUT(s) { console.log(s); }
var C=@@CASES@@; function num(x){return Math.round(x*100)/100} function rect(e){var r=e.getBoundingClientRect();return [num(r.x),num(r.y),num(r.width),num(r.height)].join(',')}
for(var i=0;i<C.length;i++){var p='grid '+C[i].join(' | ');for(var j=0;j<5;j++){var x=['t','a','b','c','h'][j],e=document.getElementById(x+i); OUT(p+' | '+x+' rect => '+rect(e));if(j>0&&j<4) OUT(p+' | '+x+' pad => '+getComputedStyle(e).paddingTop)}}
OUT('grid the end => reached');
'''
Path('neighbours.html').write_text('\n'.join(html));Path('neighbours.js').write_text(js.replace('@@CASES@@',json.dumps(cases)))
print(len(cases),'cases')
