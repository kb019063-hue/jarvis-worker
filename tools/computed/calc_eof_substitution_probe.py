#!/usr/bin/env python3
"""#998: distinguish declaration EOF from text made by var() substitution.

Run in an output directory, then tools/watch/try.sh on `substitution` there.
"""
import json
from pathlib import Path

properties = ['width', 'height', 'margin-left', 'padding-left', 'top', 'min-width',
              'font-size', 'margin', 'padding', 'inset', 'gap', 'border-radius']
values = [
    'calc(var(--u)', 'calc(1px + var(--u)', 'calc(var(--u) + 1px',
    'calc(var(--missing, 2px)', 'calc(1px + var(--u, 2px)',
    'calc(var(--u) !important', 'calc(1px + var(--u, 2px) !important',
    'calc(var(--u))', 'calc(1px + var(--u))', 'calc(var(--u) + 1px)',
    'calc(var(--missing, 2px))', 'calc(var(--u)) !important',
    '1px calc(var(--u)', '1px calc(var(--u))',
    'var(--missing, calc(1px + 2px)', 'calc(1px + 2px',
    'calc(1px + 2px)', 'calc(1px + + 2px',
    r'c\61 lc(var(--u)', r'calc(var(--u, \32 px)',
    'calc(var(--u, [a])', 'calc(var(--u, "a")',
]
html = '<!doctype html><html><head><style>html,body{margin:0}</style></head><body><div id="host" style="width:400px;height:200px;--u:5px"></div></body></html>\n'
js = r'''function OUT(s) { console.log(s); }
var C=@@CASES@@, host=document.getElementById('host');
function show(x) { return JSON.stringify(String(x)); }
function ask(prop,value,mode) {
 var e=document.createElement('div'); e.id='t'; host.appendChild(e);
 var st=null, sh=null, label='substitution '+prop+': '+value+' | '+mode;
 try {
  if (mode==='attribute') e.setAttribute('style',prop+': '+value);
  else if (mode==='cssText') e.style.cssText=prop+': '+value;
  else if (mode==='setProperty') e.style.setProperty(prop,value);
  else if (mode==='sheet') { st=document.createElement('style'); st.textContent='#t { '+prop+': '+value; document.head.appendChild(st); }
  else if (mode==='insertRule') { st=document.createElement('style'); document.head.appendChild(st); st.sheet.insertRule('#t { '+prop+': '+value); }
  else { sh=new CSSStyleSheet(); sh.replaceSync('#t { '+prop+': '+value); document.adoptedStyleSheets=[sh]; }
  var decl=mode==='sheet'||mode==='insertRule' ? st.sheet.cssRules[0].style : mode==='adopted' ? sh.cssRules[0].style : e.style;
  var cs=getComputedStyle(e), r=e.getBoundingClientRect();
  OUT(label+' | specified => '+show(decl.getPropertyValue(prop))+' '+show(decl.getPropertyPriority(prop)));
  OUT(label+' | computed => '+show(cs.getPropertyValue(prop)));
  OUT(label+' | box => '+r.width+' '+r.height+' '+r.x+' '+r.y);
 } catch(err) { OUT(label+' | error => '+err.name); }
 document.adoptedStyleSheets=[]; if(st) st.remove(); e.remove();
}
for(var i=0;i<C.length;i++) for(var j=0;j<6;j++) ask(C[i][0],C[i][1],['attribute','cssText','setProperty','sheet','insertRule','adopted'][j]);
OUT('substitution the end => reached');
'''
Path('substitution.html').write_text(html)
Path('substitution.js').write_text(js.replace('@@CASES@@', json.dumps([(p, v) for p in properties for v in values])))
print(len(properties) * len(values), 'values, six declaration doors')
