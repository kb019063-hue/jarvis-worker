#!/usr/bin/env python3
"""Independent geometry questions: imports text/fonts, never expected metrics."""
import base64
import html
import json
from pathlib import Path
ROOT=Path(__file__).resolve().parents[2];HERE=ROOT/'tests/font'
out=ROOT/'build/977-trial';out.mkdir(parents=True,exist_ok=True)
source=json.loads((HERE/'977-ignorable-oracle.json').read_text())
cases=[c for c in source['cases'] if c['public'] and c['cli']]
css='body{margin:0}span{display:inline-block;font-size:20px;line-height:60px}'
for label in source['fonts']:
    css+='@font-face{font-family:f'+label+';src:url(data:font/ttf;base64,'+base64.b64encode((HERE/f'977-{label}.ttf').read_bytes()).decode()+')}'
page='<!doctype html><meta charset=utf-8><style>'+css+'</style>'
code='function OUT(s) { console.log(s); }\n'
for i,c in enumerate(cases):
    ident=f'c{i}';page+='<div><span id="'+ident+'" style="font-family:f'+c['font']+'">'+html.escape(c['text'])+'</span></div>'
    code+='OUT('+json.dumps('977 '+c['name']+' width => ')+'+Math.round(document.getElementById('+json.dumps(ident)+').getBoundingClientRect().width*100)/100);\n'
(out/'ignorables.html').write_text(page);(out/'ignorables.js').write_text(code)
(out/'ignorables.chrome').unlink(missing_ok=True)
print(len(cases),'independent geometry questions')
