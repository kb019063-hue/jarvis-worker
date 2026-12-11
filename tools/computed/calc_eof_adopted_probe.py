#!/usr/bin/env python3
"""#998: stylesheet adoption after escaped and open function boundaries.

Run in an output directory and compare its `adopted` page using try.sh.
"""
import json
from pathlib import Path

values = [
    r'font-family: a\(b !important', r'font-family: a\)b',
    r'--x: a\(b !important', r'background-image: url(a\(b)',
    'width: calc(1px + 2px)', 'width: calc(1px + 2px',
    'width: calc(var(--x, 5px)', 'width: calc(1px + 2px } )',
    'margin: 1px calc(1px +/**/2px', 'margin: 1px/**/2px',
    'color: red', 'color: r/**/ed', 'font-family: "a(b"',
    'width: 20px !important', '--x: var(--missing, 7px)',
    'width: calc(1px + 2px); height: 10px',
    r'font-family: a\(b !important; width: 25px',
    r'font-family: a\(b; color: red', '--x: (abc', '--x: [abc',
    '--x: "abc', '--x: f(1;2', 'content: "abc',
    'width: calc(var(--x, 2px); color: red',
    'width: calc(1px + var(--x, 2px)',
    'width: calc(1px + var(--x, [a])',
    'width: calc(1px + var(--x, {a})',
    'width: calc(1px + var(--x, "a")',
]
html = '<!doctype html><html><head><style>html,body{margin:0}</style></head><body><div id="host" style="width:400px;--x:8px"></div></body></html>\n'
js = r'''function OUT(s) { console.log(s); }
var V = @@VALUES@@, host = document.getElementById('host');
function show(v) { return JSON.stringify(String(v)); }
function ask(value, mode) {
  var t=document.createElement('div'), u=document.createElement('div');
  t.id='t'; u.id='u'; host.appendChild(t); host.appendChild(u);
  var sheet=new CSSStyleSheet(), text='#t { '+value+' } #u { width: 30px; height: 11px; color: rgb(9, 9, 9) }';
  var label='adopted '+value+' | '+mode;
  try {
    if (mode === 'replace') sheet.replaceSync(text);
    else if (mode === 'insert') { sheet.insertRule('#t { '+value+' }', 0); sheet.insertRule('#u { width: 30px; height: 11px; color: rgb(9, 9, 9) }', 1); }
    else { sheet.insertRule('#t { }', 0); sheet.insertRule('#u { width: 30px; height: 11px; color: rgb(9, 9, 9) }', 1); sheet.cssRules[0].style.cssText=value; }
    document.adoptedStyleSheets=[sheet];
    OUT(label+' | rules => '+sheet.cssRules.length);
    for(var i=0;i<sheet.cssRules.length;i++) OUT(label+' | rule '+i+' => '+sheet.cssRules[i].cssText);
    var a=getComputedStyle(t), b=getComputedStyle(u), rect=u.getBoundingClientRect();
    OUT(label+' | first => '+show(a.width)+' '+show(a.marginLeft)+' '+show(a.color)+' '+show(a.fontFamily));
    OUT(label+' | second => '+show(b.width)+' '+show(b.height)+' '+show(b.color));
    OUT(label+' | second box => '+rect.width+' '+rect.height);
  } catch(e) { OUT(label+' | error => '+e.name); }
  document.adoptedStyleSheets=[]; host.removeChild(t); host.removeChild(u);
}
for(var i=0;i<V.length;i++) { ask(V[i], 'replace'); ask(V[i], 'insert'); ask(V[i], 'rule cssText'); }
OUT('adopted the end => reached');
'''
Path('adopted.html').write_text(html)
Path('adopted.js').write_text(js.replace('@@VALUES@@', json.dumps(values)))
print(len(values), 'values, three adoption paths')
