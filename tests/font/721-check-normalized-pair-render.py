#!/usr/bin/env python3
"""Normalized pairs through a configured real CLI entry point via independently known ink/area.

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
    return json.loads((ROOT/'tests/font/721-normalized-pair-oracle.json').read_text())['cases']


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--binary',default='build/721-cli')
    args=parser.parse_args()
    directory=ROOT/'build/721-render';directory.mkdir(parents=True,exist_ok=True)
    definitions=''
    for label in ['base','composite','literal']:
        encoded=base64.b64encode((ROOT/f'tests/font/721-{label}.ttf').read_bytes()).decode()
        definitions+='@font-face{font-family:'+label+';src:url(data:font/ttf;base64,'+encoded+')}'
    passed=0
    for case in cases():
        name,text,expected=case["name"],case["text"],case["ink_extent"]
        families="base,composite" if case["mode"]=="named" else "base"
        extra=''
        if case.get('literal'):
            families='base,literal,composite'
            if case['canonical_range']:
                encoded=base64.b64encode((ROOT/'tests/font/721-literal.ttf').read_bytes()).decode()
                extra='@font-face{font-family:literal;src:url(data:font/ttf;base64,'+encoded+');unicode-range:U+00C1}'
        paths=[] if case["mode"]=="named" else [str(ROOT/"tests/font/721-composite.ttf")]
        html=directory/(name+'.html');png=directory/(name+'.png')
        html.write_text('<!doctype html><meta charset=utf-8><style>body{margin:30px;background:white}'+definitions+extra+
                        'div{font:20px '+families+';line-height:60px;color:black}</style><div>'+text+'</div>')
        png.unlink(missing_ok=True)
        subprocess.run([str(Path(args.binary).resolve()),str(len(paths)),*paths,'--render-png',str(png),str(html)],capture_output=True,check=True,timeout=30)
        image=read_png(png)
        black=[(x,y) for y in range(image.height) for x in range(image.width) if image.at(x,y)==(0,0,0,255)]
        ink=max(x for x,y in black)-min(x for x,y in black)+1 if black else 0
        ok=ink==expected and len(black)==case["black_area"]
        passed+=ok
        print(f'{name}: ink={ink}/{expected}, black-area={len(black)}/{case["black_area"]}: {"PASS" if ok else "FAIL"}',flush=True)
    print(f'normalized-pair CLI fixture: {passed}/{len(cases())}',flush=True)
    return passed!=len(cases())


if __name__=='__main__':
    raise SystemExit(main())
