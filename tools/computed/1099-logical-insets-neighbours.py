#!/usr/bin/env python3
"""Logical inset controls at cascade, layout and CSSOM boundaries (Phase 1099)."""
import json
from pathlib import Path

modes = ['horizontal-tb', 'vertical-rl', 'vertical-lr', 'sideways-rl', 'sideways-lr']
declarations = [
    '', 'inset:10px', 'top:10%;right:20%', 'inset-inline-start:10px',
    'inset-block:5px 10px;inset-inline:10% 20%',
    'inset-inline-start:12px;left:21px', 'inset:0', 'right:20px;margin-right:10px',
    'inset-inline-start:calc(10% + 1px)', 'left:var(--missing, 0px)',
    'left:10px;writing-mode:inherit', 'inset:10px;width:auto;height:auto',
]
scenarios = ['normal', 'hidden', 'hidden-parent', 'contents', 'detached', 'pseudo', 'relative', 'fixed']
cases = [(m,d,v,k) for m in modes for d in ['ltr','rtl'] for v in declarations for k in scenarios]
html = '''<!doctype html><html><head><style>
html,body { margin:0 } #box::before { content:"x"; position:absolute; top:3px; left:4px }
</style></head><body></body></html>\n'''
js = r'''function OUT(s) { console.log(s); }
var C=@@CASES@@, props=['top','right','bottom','left','inset-inline-start','inset-inline-end','inset-block-start','inset-block-end','inset-inline','inset-block','position','display'];
for(var i=0;i<C.length;i++) {
 var a=C[i], p=document.createElement('div'), e=document.createElement('div');
 p.style.cssText='position:relative;width:330px;height:190px;padding:7px;border:3px solid;writing-mode:horizontal-tb;direction:ltr';
 e.id='box'; e.style.cssText='position:'+(a[3]==='relative'?'relative':a[3]==='fixed'?'fixed':'absolute')+';width:50px;height:20px;writing-mode:'+a[0]+';direction:'+a[1]+';'+a[2];
 p.appendChild(e); document.body.appendChild(p);
 if(a[3]==='hidden')e.hidden=true;
 if(a[3]==='hidden-parent')p.hidden=true;
 if(a[3]==='contents')e.style.display='contents';
 if(a[3]==='detached')p.remove();
 var s=getComputedStyle(e,a[3]==='pseudo'?'::before':null), label='neighbour '+a.join(' | ');
 for(var j=0;j<props.length;j++) OUT(label+' | '+props[j]+' => '+JSON.stringify(s.getPropertyValue(props[j])));
 OUT(label+' | style => '+JSON.stringify(e.style.cssText));
 p.remove();
}
OUT('neighbour the end => reached');
'''
Path('neighbours.html').write_text(html)
Path('neighbours.js').write_text(js.replace('@@CASES@@', json.dumps(cases)))
print(len(cases), 'cases')
