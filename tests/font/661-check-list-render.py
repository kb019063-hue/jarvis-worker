#!/usr/bin/env python3
"""CSS Fonts named-list fallback via real CLI pixels and independent metrics.

python3 tests/font/661-check-list-render.py --binary build/litebird
The saved base must fail. Not an external-browser screenshot comparison.
"""
import argparse
import base64
from pathlib import Path
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'tools/conformance'))
from render_check import read_png


def face(family, source, descriptors=''):
    encoded = base64.b64encode((ROOT/'tests/font'/('661-'+source+'.ttf')).read_bytes()).decode()
    return '@font-face{font-family:'+family+';src:url(data:font/ttf;base64,'+encoded+');'+descriptors+'}'


def cases():
    definitions = face('First','first')+face('Second','second')+face('Third','third')
    return [
        ('second-family',definitions,'First,Second','XYX',80),
        ('reverse-order',definitions,'Second,First','XYX',80),
        ('third-family',definitions,'First,Second,Third','XYZ',80),
        ('last-resort',definitions,'First,Third','XYX',100),
        ('missing-name',definitions,'Absent,First,Second','XYX',80),
        ('quoted-comma',face('"First, Part"','first')+face('Second','second'),'"First, Part",Second','XYX',80),
        ('duplicate',definitions,'First,First,Second','XYX',80),
        ('weight-first',definitions+face('First','third','font-weight:700'),'First,Second','XYX',80),
        ('failed-source',definitions+'@font-face{font-family:Broken;src:url(data:font/ttf,broken)}','Broken,First,Second','XYX',80),
        ('supplementary',definitions,'Second,First','\U0001f600Y\U0001f600',80),
        ('rtl-list',definitions,'First,Second','\u05d0\u05d1\u05d0',80),
        ('single-control',definitions,'Third','XYX',140),
    ]


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--binary',default='build/litebird')
    args=parser.parse_args()
    binary=str(Path(args.binary).resolve())
    directory=ROOT/'build/661-render';directory.mkdir(parents=True,exist_ok=True)
    failures=0
    for name,css,families,text,expected in cases():
        html=directory/(name+'.html');png=directory/(name+'.png')
        html.write_text('<!doctype html><meta charset=utf-8><style>body{margin:0;background:white}'+css+
                        'div{font-size:20px;line-height:20px;color:black;font-family:'+families+'}</style><div>'+text+'</div>')
        subprocess.run([binary,'--render-png',str(png),str(html)],capture_output=True,check=True,timeout=30)
        image=read_png(png)
        black=[(x,y) for y in range(image.height) for x in range(image.width) if image.at(x,y)==(0,0,0,255)]
        actual=max(x for x,y in black)-min(x for x,y in black)+1 if black else 0
        ok=actual==expected and len(black)==1200
        failures+=not ok
        print(f'{name}: ink={actual} expected={expected}, black area={len(black)} expected=1200: {"PASS" if ok else "FAIL"}',flush=True)
    print(f'font-family list real CLI: {len(cases())-failures}/{len(cases())} pass')
    return bool(failures)


if __name__=='__main__':
    raise SystemExit(main())
