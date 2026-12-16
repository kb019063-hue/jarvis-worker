#!/usr/bin/env python3
"""Cell hints against authored rules, inline styles, and cascade keywords."""
from pathlib import Path
import json
rules=['','padding:0','padding:3px','padding:3px!important','padding-left:0','all:initial']
inlines=['','padding:0','padding:4px','padding:revert','padding:revert-layer','padding:unset','padding-left:revert','padding-left:revert-layer','all:revert','all:revert-layer','padding:0!important','padding:revert!important']
attrs=['','cellpadding="0"','cellpadding="4"']
cases=[]; html=['<!doctype html><style>body{margin:0}i{display:block;width:20px;height:10px}table{margin:0}</style>']
for a in attrs:
 for r in rules:
  for s in inlines:
   i=len(cases);cases.append([a,r,s]);html.append(f'<style>#e{i}{{{r}}}</style><table id="t{i}" {a}><tr><td id="e{i}" style="{s}"><i></i></td></tr></table>')
js='''function OUT(s) { console.log(s); }
var C=@@CASES@@;function round(n){return Math.round(n*100)/100}
for(var i=0;i<C.length;i++){var e=document.getElementById('e'+i),t=document.getElementById('t'+i),p='cascade '+C[i].join(' | '),s=getComputedStyle(e),r=e.getBoundingClientRect(),q=t.getBoundingClientRect();for(var j=0;j<4;j++){var prop=['padding-top','padding-right','padding-bottom','padding-left'][j];OUT(p+' | '+prop+' => '+s.getPropertyValue(prop))}OUT(p+' | cell size => '+round(r.width)+','+round(r.height));OUT(p+' | table size => '+round(q.width)+','+round(q.height));}
OUT('cascade the end => reached');
'''
Path('cascade.html').write_text('\n'.join(html));Path('cascade.js').write_text(js.replace('@@CASES@@',json.dumps(cases)));print(len(cases),'cases')
