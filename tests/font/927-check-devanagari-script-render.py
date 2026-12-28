#!/usr/bin/env python3
"""Devanagari script runs through a configured real CLI entry point via independently known ink/area.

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


def cases(key='cases'):
    return json.loads((ROOT/'tests/font/927-devanagari-script-oracle.json').read_text())[key]


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--binary',default='build/927-cli')
    parser.add_argument('--diagnostic-normalization',action='store_true',help='run the ten rich-font normalization contracts repaired in Phase955 (formerly a separate red diagnostic)')
    parser.add_argument('--diagnostic-context',action='store_true',help='run the separate known word-context gap; expected to fail')
    args=parser.parse_args()
    selected=cases('normalization_diagnostic' if args.diagnostic_normalization else 'word_context_diagnostic' if args.diagnostic_context else 'cases')
    directory=ROOT/'build/927-render';directory.mkdir(parents=True,exist_ok=True)
    definitions=''
    for label in ['base','whole','features','nominal']:
        encoded=base64.b64encode((ROOT/f'tests/font/927-{label}.ttf').read_bytes()).decode()
        definitions+='@font-face{font-family:'+label+';src:url(data:font/ttf;base64,'+encoded+')}'
    encoded=base64.b64encode((ROOT/'tests/font/927-base.ttf').read_bytes()).decode()
    definitions+='@font-face{font-family:trap;src:url(data:font/ttf;base64,'+encoded+');unicode-range:U+E000}'
    passed=0
    for case in selected:
        name,text,expected=case["name"],case["text"],case["ink_extent"]
        families=case['families']
        extra=''
        paths=[str(ROOT/f"tests/font/927-{label}.ttf") for label in case['installed']]
        html=directory/(name+'.html');png=directory/(name+'.png')
        html.write_text('<!doctype html><meta charset=utf-8><style>body{margin:30px;background:white}'+definitions+extra+
                        'div{font:20px '+families+';line-height:60px;color:black;direction:'+case['direction']+'}</style><div>'+text+'</div>')
        png.unlink(missing_ok=True)
        subprocess.run([str(Path(args.binary).resolve()),str(len(paths)),*paths,'--render-png',str(png),str(html)],capture_output=True,check=True,timeout=30)
        image=read_png(png)
        black=[(x,y) for y in range(image.height) for x in range(image.width) if image.at(x,y)==(0,0,0,255)]
        ink=max(x for x,y in black)-min(x for x,y in black)+1 if black else 0
        ok=ink==expected and len(black)==case["black_area"]
        passed+=ok
        print(f'{name}: ink={ink}/{expected}, black-area={len(black)}/{case["black_area"]}: {"PASS" if ok else "FAIL"}',flush=True)
    print(f'Devanagari script CLI fixture: {passed}/{len(selected)}',flush=True)
    return passed!=len(selected)


if __name__=='__main__':
    raise SystemExit(main())
