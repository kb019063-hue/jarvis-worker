#!/usr/bin/env python3
"""Real CLI ink/area contracts independently derived from HB + font outlines.

Uses Phase927's deterministic public-API fixture host (build with its
927-build-cli-fixture.py), never engine measurements as expected answers.
"""
import argparse
import base64
import html
import hashlib
import json
from pathlib import Path
import subprocess
import sys
ROOT=Path(__file__).resolve().parents[2]
sys.path.insert(0,str(ROOT/'tools/conformance'))
from render_check import read_png
p=argparse.ArgumentParser(description=__doc__)
p.add_argument('--binary',default='build/955-cli')
a=p.parse_args()
oracle=json.loads((ROOT/'tests/font/955-nukta-oracle.json').read_text())
# Missing-component inputs still contain missing glyphs in the direct-face
# suite. The public matcher may choose another face there: do not pretend its
# platform-dependent notdef ink is a rendering contract.
cases=[c for c in oracle['cases'] if (c['font'] in ('full','no-ignorable','no-space') and not c['name'].startswith('full-long-')) or (c['name']==c['font']+'-'+c['name'].split('-')[-1] and c['font'] in ('no-base','no-nukta','nominal'))]
cases+=oracle['fragments']
css=''
for label in oracle['fonts']:
    data=base64.b64encode((ROOT/f'tests/font/955-{label}.ttf').read_bytes()).decode()
    css+='@font-face{font-family:f'+label+';src:url(data:font/ttf;base64,'+data+')}'
for label in ('full','no-ignorable','no-space'):
    data=base64.b64encode((ROOT/f'tests/font/955-{label}.ttf').read_bytes()).decode()
    css+='@font-face{font-family:fragment'+label+';src:url(data:font/ttf;base64,'+data+');unicode-range:U+0300-036F}'
css+='@font-face{font-family:fragmentbase;src:url(data:font/ttf;base64,'+base64.b64encode((ROOT/'tests/font/955-full.ttf').read_bytes()).decode()+');unicode-range:U+0931}'
out=ROOT/'build/955-render';out.mkdir(parents=True,exist_ok=True)
passed=0
for c in cases:
    page=out/(c['name']+'.html'); png=out/(c['name']+'.png')
    family='fragmentbase,fragment'+c['font'] if '-fragment-' in c['name'] else 'f'+c['font']
    page.write_text('<!doctype html><meta charset=utf-8><style>body{margin:30px;background:white}'+css+'div{font-size:20px;line-height:60px;color:black}</style><div style="font-family:'+family+'">'+html.escape(c['text'])+'</div>')
    png.unlink(missing_ok=True)
    subprocess.run([str(Path(a.binary).resolve()),'0','--render-png',str(png),str(page)],check=True,capture_output=True,timeout=30)
    image=read_png(png)
    black=[(x,y) for y in range(image.height) for x in range(image.width) if image.at(x,y)==(0,0,0,255)]
    ink=max(x for x,y in black)-min(x for x,y in black)+1 if black else 0
    xmin=min(x for x,y in black) if black else 0; ymax=max(y for x,y in black) if black else 0
    signature=';'.join(f'{x}:{y}' for x,y in sorted((x-xmin,ymax-y) for x,y in black))
    digest=hashlib.sha256(signature.encode()).hexdigest()
    ok=ink==c['ink_extent'] and len(black)==c['black_area'] and digest==c['ink_sha256'];passed+=ok
    print(f"{c['name']}: extent {ink}/{c['ink_extent']} area {len(black)}/{c['black_area']} spatial-ink {'PASS' if digest==c['ink_sha256'] else 'FAIL'} {'PASS' if ok else 'FAIL'}",flush=True)
print(f'Nukta955 CLI: {passed}/{len(cases)}',flush=True)
sys.exit(passed!=len(cases))
