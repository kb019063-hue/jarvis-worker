#!/usr/bin/env python3
"""Generate logical inset controls for Chromium and tools/watch/try.sh."""
import json
from pathlib import Path

modes = ['horizontal-tb', 'vertical-rl', 'vertical-lr', 'sideways-rl', 'sideways-lr']
directions = ['ltr', 'rtl']
positions = ['absolute', 'fixed', 'relative', 'static']
declarations = [
    '', 'left:10px', 'top:10px;right:20px',
    'left:11px;right:13px;top:7px;bottom:9px',
    'inset-inline-start:10px', 'inset-block-end:12px',
    'inset-inline:10% 20%;inset-block:5px 15px',
    'left:10px;inset-inline-start:20px',
    'inset-inline-start:20px;left:10px',
    'inset:auto', 'left:-5px;bottom:25%',
]
cases = [(m,d,p,v) for m in modes for d in directions for p in positions for v in declarations]
html = '<!doctype html><html><head><style>html,body{margin:0}</style></head><body></body></html>\n'
script = r'''function OUT(s) { console.log(s); }
var C=@@CASES@@, props=['top','right','bottom','left','inset-inline-start','inset-inline-end','inset-block-start','inset-block-end','inset-inline','inset-block'];
for (var i=0;i<C.length;i++) {
 var c=C[i], parent=document.createElement('div'), e=document.createElement('div');
 parent.style.cssText='position:relative;width:400px;height:200px;writing-mode:'+c[0]+';direction:'+c[1];
 e.style.cssText='position:'+c[2]+';width:50px;height:20px;'+c[3];parent.appendChild(e);document.body.appendChild(parent);
 var s=getComputedStyle(e), label='logical '+c.join(' | ');
 for (var j=0;j<props.length;j++) OUT(label+' | '+props[j]+' => '+JSON.stringify(s.getPropertyValue(props[j])));
 var r=e.getBoundingClientRect();
 OUT(label+' | rect size => '+[r.width,r.height].join(','));
 OUT(label+' | inline text => '+JSON.stringify(e.style.cssText));
 parent.remove();
}
OUT('logical the end => reached');
'''
Path('insets.html').write_text(html)
Path('insets.js').write_text(script.replace('@@CASES@@', json.dumps(cases)))
print(len(cases), 'cases')
