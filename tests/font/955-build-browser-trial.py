#!/usr/bin/env python3
"""Independent browser/main/candidate questions; never imports expected widths."""
import base64
import html
import json
from pathlib import Path
ROOT=Path(__file__).resolve().parents[2]
HERE=ROOT/'tests/font'
out=ROOT/'build/955-trial';out.mkdir(parents=True,exist_ok=True)
source=json.loads((HERE/'955-nukta-oracle.json').read_text())
cases=[{'name':'955 '+c['name'],'text':c['text'],'families':'f'+c['font']} for c in source['cases'] if c['font']!='no-composite' and (c['font'] in ('full','no-ignorable','no-space') or c['name']==c['font']+'-'+c['name'].split('-')[-1])]
cases += [{'name':'955 '+c['name'],'text':c['text'],'families':'fragmentbase,fragment'+c['font']} for c in source['fragments']]
prior=json.loads((HERE/'927-devanagari-script-oracle.json').read_text())
cases += [{'name':'927 '+c['name'],'text':c['text'],'families':c['families']} for c in prior['cases']+prior['word_context_diagnostic'] if c['families'] in ('features','nominal','base,whole') and not c['name'].startswith('named-')]
fonts={('f'+label):HERE/f'955-{label}.ttf' for label in source['fonts']}
fonts.update({label:HERE/f'927-{label}.ttf' for label in ('base','whole','features','nominal')})
css='body{margin:0}span{display:inline-block;font-size:20px;line-height:60px}'
for label,path in fonts.items():
    css+='@font-face{font-family:'+label+';src:url(data:font/ttf;base64,'+base64.b64encode(path.read_bytes()).decode()+')}'
for label in ('full','no-ignorable','no-space'):
    data=base64.b64encode((HERE/f'955-{label}.ttf').read_bytes()).decode()
    css+='@font-face{font-family:fragment'+label+';src:url(data:font/ttf;base64,'+data+');unicode-range:U+0300-036F}'
css+='@font-face{font-family:fragmentbase;src:url(data:font/ttf;base64,'+base64.b64encode((HERE/'955-full.ttf').read_bytes()).decode()+');unicode-range:U+0931}'
page='<!doctype html><meta charset=utf-8><style>'+css+'</style>'
code='function OUT(s) { console.log(s); }\n'
for i,c in enumerate(cases):
    ident=f'c{i}'
    page+='<div><span id="'+ident+'" style="font-family:'+c['families']+'">'+html.escape(c['text'])+'</span></div>'
    code+='OUT('+json.dumps(c['name']+' width => ')+'+Math.round(document.getElementById('+json.dumps(ident)+').getBoundingClientRect().width*100)/100);\n'
(out/'nukta.html').write_text(page);(out/'nukta.js').write_text(code)
(out/'nukta.chrome').unlink(missing_ok=True)
print(len(cases),'independent browser questions')
