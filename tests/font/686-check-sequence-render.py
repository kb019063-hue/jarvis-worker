#!/usr/bin/env python3
"""Real CLI variation glyph selection via independently known ink/area.

Not an external-browser screenshot oracle. FontTools fixes the advances and
outlines; the PNG reader is independent of the engine's renderer/writer.
"""
import argparse
import base64
import json
from pathlib import Path
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0,str(ROOT/'tools/conformance'))
from render_check import read_png


def cases():
    return json.loads((ROOT/'tests/font/686-sequence-oracle.json').read_text())['cases']


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--binary',default='build/litebird')
    args=parser.parse_args()
    directory=ROOT/'build/686-render';directory.mkdir(parents=True,exist_ok=True)
    definitions=''
    for label in ['plain','variant','default']:
        encoded=base64.b64encode((ROOT/f'tests/font/686-{label}.ttf').read_bytes()).decode()
        definitions+='@font-face{font-family:'+label+';src:url(data:font/ttf;base64,'+encoded+')}'
    passed=0
    for case in cases():
        name,text,expected=case["name"],case["text"],case["ink_extent"]
        families=",".join(case["families"])
        html=directory/(name+'.html');png=directory/(name+'.png')
        html.write_text('<!doctype html><meta charset=utf-8><style>body{margin:0;background:white}'+definitions+
                        'div{font:20px '+families+';line-height:20px;color:black}</style><div>'+text+'</div>')
        png.unlink(missing_ok=True)
        subprocess.run([str(Path(args.binary).resolve()),'--render-png',str(png),str(html)],capture_output=True,check=True,timeout=30)
        image=read_png(png)
        black=[(x,y) for y in range(image.height) for x in range(image.width) if image.at(x,y)==(0,0,0,255)]
        ink=max(x for x,y in black)-min(x for x,y in black)+1 if black else 0
        ok=ink==expected and len(black)==1200
        passed+=ok
        print(f'{name}: ink={ink}/{expected}, black-area={len(black)}/1200: {"PASS" if ok else "FAIL"}',flush=True)
    print(f'named-sequence real CLI: {passed}/{len(cases())}',flush=True)
    return passed!=len(cases())


if __name__=='__main__':
    raise SystemExit(main())
