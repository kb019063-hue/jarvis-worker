#!/usr/bin/env python3
"""Write an uncached browser/main/PR geometry trial for the script-plan fonts.

Run tools/watch/try.sh on build/927-trial/danda afterwards. This is separate
from the pinned HarfBuzz contracts; browser disagreements are not accepted
as passing shaping expectations. Installed fallback is not browser-configured.
"""
import base64
import html
import json
from pathlib import Path

ROOT=Path(__file__).resolve().parents[2]
HERE=ROOT/'tests/font'
out=ROOT/'build/927-trial';out.mkdir(parents=True,exist_ok=True)
oracle=json.loads((HERE/'927-devanagari-script-oracle.json').read_text())
cases=oracle['cases']+oracle['word_context_diagnostic']
selected=[c for c in cases if c['families'] in ('features','nominal','base,whole') and not c['name'].startswith('named-')]
css='body{margin:0}span{display:inline-block;font-size:20px;line-height:60px}'
for name in ('base','whole','features','nominal'):
    data=base64.b64encode((HERE/f'927-{name}.ttf').read_bytes()).decode()
    css+='@font-face{font-family:'+name+';src:url(data:font/ttf;base64,'+data+')}'
page='<!doctype html><meta charset=utf-8><style>'+css+'</style>'
code='function OUT(s) { console.log(s); }\n'
for i,c in enumerate(selected):
    ident=f'c{i}'
    page+='<div><span id="'+ident+'" style="font-family:'+c['families']+'">'+html.escape(c['text'])+'</span></div>'
    question='927 '+c['name']+' width => '
    code+='OUT('+json.dumps(question)+'+Math.round(document.getElementById('+json.dumps(ident)+').getBoundingClientRect().width*100)/100);\n'
(out/'danda.html').write_text(page)
(out/'danda.js').write_text(code)
# Never keep a reference answer when a new trial has just been generated.
(out/'danda.chrome').unlink(missing_ok=True)
print(f'{len(selected)} independent browser questions written to {out}')
