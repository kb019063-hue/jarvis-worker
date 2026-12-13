#!/usr/bin/env python3
"""Escape/priority boundaries at each declaration door (#1087).

Generate in a fresh directory and use tools/watch/try.sh on `escape`.
"""
import json
from pathlib import Path

B = '\\'
properties = ['animation-name', 'transition-property', 'counter-reset', 'background-image',
              'font-family', 'content', 'width', 'color', 'transform', 'grid-area', '--x']
values = [
    'none', 'n'+B+'\none', 'n'+B+'\rone', 'n'+B+'\r\none', 'n'+B+'\fone',
    'none'+B, 'none'+B+'\n', B+'\nnone', 'none'+B+'\n x',
    '"a'+B+'\nb"', "'a"+B+"\nb'", '"a'+B+'\rb"', '"a'+B+'\r\nb"',
    'url("a'+B+'\nb")', 'url(a'+B+'\nb)', 'var(--u, a'+B+'\nb)',
    'a'+B+B+'b', 'a'+B+'28 b', 'a'+B+'20 b', 'a'+B+'21 important',
]
priority_values = [
    'abc !important', r'abc !im\70 ortant', r'abc !\69 mportant',
    r'abc !impor\74 ant', r'abc !\69\6d\70\6f\72\74\61\6e\74',
    r'abc !\000069mportant', r'abc !im\70 ortant  ', r'abc !im\70 ortantx',
    r'abc \21 important', r'abc \!important', r'abc !im/**/portant',
    r'abc !/**/im\70 ortant', r'abc !im\70 /**/ortant',
    r'abc !im\70 ortant !important', r'abc !important !im\70 ortant',
    r'abc !im\70 ortant;', r'abc !im\70 ortant; color: red',
    r'"abc !im\70 ortant"', r'var(--u, !im\70 ortant)',
    r'[a !im\70 ortant]', r'{a !im\70 ortant}', r'(a !im\70 ortant)',
    r'a\(b !im\70 ortant', r'a\)b !im\70 ortant',
]
cases = [(p, v) for p in properties for v in values]
cases += [(p, v) for p in ['--x', 'animation-name', 'transition-property', 'counter-reset', 'background-image', 'color'] for v in priority_values]
html = '<!doctype html><html><head><style>html,body{margin:0}</style></head><body><div id="host" style="--u: good"></div></body></html>\n'
js = r'''function OUT(s) { console.log(s); }
var C=@@CASES@@, host=document.getElementById('host');
function show(x){return JSON.stringify(String(x));}
function ask(prop, value, mode) {
 var e=document.createElement('div');e.id='t';host.appendChild(e);
 var sheet=null, st=null, label='escape '+prop+' '+JSON.stringify(value)+' | '+mode;
 try {
  if(mode==='attribute') e.setAttribute('style',prop+': '+value);
  else if(mode==='cssText') e.style.cssText=prop+': '+value;
  else if(mode==='setProperty') e.style.setProperty(prop,value);
  else if(mode==='sheet') {st=document.createElement('style');st.textContent='#t { '+prop+': '+value+' }';document.head.appendChild(st);}
  else if(mode==='sheet EOF') {st=document.createElement('style');st.textContent='#t { '+prop+': '+value;document.head.appendChild(st);}
  else if(mode==='insertRule') {st=document.createElement('style');document.head.appendChild(st);st.sheet.insertRule('#t { '+prop+': '+value+' }');}
  else {sheet=new CSSStyleSheet();sheet.replaceSync('#t { '+prop+': '+value+' }');document.adoptedStyleSheets=[sheet];}
  var decl=st ? st.sheet.cssRules[0].style : sheet ? sheet.cssRules[0].style : e.style;
  OUT(label+' | value => '+show(decl.getPropertyValue(prop)));
  OUT(label+' | priority => '+show(decl.getPropertyPriority(prop)));
  OUT(label+' | cssText => '+show(decl.cssText));
  OUT(label+' | computed => '+show(getComputedStyle(e).getPropertyValue(prop)));
 } catch(err){OUT(label+' | error => '+err.name);}
 document.adoptedStyleSheets=[];if(st)st.remove();e.remove();
}
for(var i=0;i<C.length;i++) for(var j=0;j<7;j++) ask(C[i][0],C[i][1],['attribute','cssText','setProperty','sheet','sheet EOF','insertRule','adopted'][j]);
OUT('escape the end => reached');
'''
Path('escape.html').write_text(html)
Path('escape.js').write_text(js.replace('@@CASES@@', json.dumps(cases)))
print(len(cases), 'values, seven declaration doors')
