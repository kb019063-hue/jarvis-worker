#!/usr/bin/env python3
"""Generate a small independent media-query regression page (mq3).

Usage: python3 tools/watch/gen_mq3.py [output-directory]
Then run: tools/watch/try.sh OUTPUT/mq3
"""
import json
import sys
from pathlib import Path

QUERIES = [
    'only screen and not (hover: hover)',
    'not print and (width > 50rem)',
    'screen and ((width > 400px) or (height < 700px))',
    '(width: calc(100vw - 1px))',
    '(orientation: portrait) and (min-resolution: 2dppx)',
    'screen/**/and/**/(color)',
    '(hover: none) or (forced-colors: active)',
    'not (unknown: value) and (width > 1px)',
    'screen and ((width > 1px) or (unknown))',
    'not (width > 1px) and (width > 2px)',
    'not screen and (width > 1px)',
    'screen and (width > calc(100vw - 1px))',
    '(color: 0) or (monochrome: 0)',
    '(width > 10px) or (width < 1000px) and (height > 10px)',
    'only all and ((width > 1px) and (height > 1px))',
    'not only print',
    'not (prefers-color-scheme: dark) and (orientation: landscape)',
    '(min-device-width: 50em)',
    '(aspect-ratio >= 1/1)',
    'not (height < 200px)',
    '(width: 800px), (height: 600px)',
    '(width: 800px), , print',
    'not print and (color: 8)',
    '(not (width > 1px)) or (height > 1px)',
    '(width > 1px) and (not (height > 1px))',
    '(width/**/>/**/1px)',
    'screen and ((width > 1px) or (height > 2px)) and (color)',
    '((width > 1px) and (height > 2px)) or (color)',
    '((min-width: 700px) or (max-height: 500px))',
    '(color-gamut: p3) or (width: 800px)',
    '(hover: none) and (any-pointer: none)',
    'only screen and (orientation: landscape)',
    '(resolution: 1dppx) and (color: 8)',
    '((width: 1px) and (height: 1px)) or (width: 800px)',
]

HTML = '''<!doctype html><meta charset="utf-8"><style>body{margin:0}#T{width:10px;height:10px}</style><div id="T"></div>'''
JS = '''function OUT(s) { console.log(s); }
var Q = %s;
window.T=document.getElementById('T');
window.ASK=function(f){try{return String(f())}catch(e){return 'threw '+e.name}};
OUT("mq3 the window => "+innerWidth+" by "+innerHeight+", ratio "+devicePixelRatio);
for (var q of Q) {
  OUT('mq3 '+JSON.stringify(q)+' | matchMedia matches => '+ASK(()=>matchMedia(q).matches));
  OUT('mq3 '+JSON.stringify(q)+' | matchMedia media => '+ASK(()=>matchMedia(q).media));
  var s=document.createElement('style');s.media=q;s.textContent='#T{margin-left:7px}';document.head.appendChild(s);
  OUT('mq3 '+JSON.stringify(q)+' | sheet media => '+ASK(()=>s.sheet.media.mediaText));
  OUT('mq3 '+JSON.stringify(q)+' | layout => '+ASK(()=>getComputedStyle(T).marginLeft));s.remove();
  var r=document.createElement('style');r.textContent='@media '+q+'{#T{margin-left:9px}}';document.head.appendChild(r);
  OUT('mq3 '+JSON.stringify(q)+' | CSSOM @media => '+ASK(()=>r.sheet.cssRules[0].conditionText));
  OUT('mq3 '+JSON.stringify(q)+' | @media layout => '+ASK(()=>getComputedStyle(T).marginLeft));r.remove();
}
''' % json.dumps(QUERIES)

out = Path(sys.argv[1]) if len(sys.argv) > 1 else Path('.')
out.mkdir(parents=True, exist_ok=True)
(out / 'mq3.html').write_text(HTML)
(out / 'mq3.js').write_text(JS)
print(f'{len(QUERIES)} queries')
