#!/usr/bin/env python3
"""Real CLI variation glyph selection via independently known ink/area.

Not an external-browser screenshot oracle. FontTools fixes the advances and
outlines; the PNG reader is independent of the engine's renderer/writer.
"""
import argparse
import base64
from pathlib import Path
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0,str(ROOT/'tools/conformance'))
from render_check import read_png


def cases():
    return [
        ('ordinary','XXX',60),
        ('default','X\ufe0eXX',60),
        ('nondefault','X\ufe0fXX',80),
        ('supplementary-base','\U0001f600\ufe0fXX',100),
        ('supplementary-selector','X\U000e0100XX',100),
        ('last-selector','X\U000e01efXX',80),
        ('unknown-selector','X\ufe01XX',60),
        ('unmapped-base','Z\ufe0fXX',60),
        ('repeated-selector','X\ufe0f\ufe0fXX',80),
        ('precomposed','\u00c5\ufe0fXX',80),
        ('rtl','\u05d0\u05d0\ufe0f\u05d1',80),
    ]


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--binary',default='build/litebird')
    args=parser.parse_args()
    directory=ROOT/'build/684-render';directory.mkdir(parents=True,exist_ok=True)
    encoded=base64.b64encode((ROOT/'tests/font/684-variation.ttf').read_bytes()).decode()
    definitions='@font-face{font-family:Variation684;src:url(data:font/ttf;base64,'+encoded+')}'
    passed=0
    for name,text,expected in cases():
        html=directory/(name+'.html');png=directory/(name+'.png')
        html.write_text('<!doctype html><meta charset=utf-8><style>body{margin:0;background:white}'+definitions+
                        'div{font:20px Variation684;line-height:20px;color:black}</style><div>'+text+'</div>')
        png.unlink(missing_ok=True)
        subprocess.run([str(Path(args.binary).resolve()),'--render-png',str(png),str(html)],capture_output=True,check=True,timeout=30)
        image=read_png(png)
        black=[(x,y) for y in range(image.height) for x in range(image.width) if image.at(x,y)==(0,0,0,255)]
        ink=max(x for x,y in black)-min(x for x,y in black)+1 if black else 0
        ok=ink==expected and len(black)==1200
        passed+=ok
        print(f'{name}: ink={ink}/{expected}, black-area={len(black)}/1200: {"PASS" if ok else "FAIL"}',flush=True)
    print(f'cmap14 real CLI: {passed}/{len(cases())}',flush=True)
    return passed!=len(cases())


if __name__=='__main__':
    raise SystemExit(main())
