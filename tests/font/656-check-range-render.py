#!/usr/bin/env python3
"""Real CLI/independent PNG check for CSS Fonts unicode-range composites.

python3 tests/font/656-check-range-render.py --binary build/litebird
The saved base must fail; fontTools fixture cmap/metrics are the oracle.
No external-browser screenshot parity is claimed.
"""
import argparse
import base64
from pathlib import Path
import subprocess
import sys

ROOT=Path(__file__).resolve().parents[2]
sys.path.insert(0,str(ROOT/'tools/conformance'))
from render_check import read_png


def source(name):
    return 'url(data:font/ttf;base64,'+base64.b64encode((ROOT/'tests/font'/('656-'+name+'.ttf')).read_bytes()).decode()+')'


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--binary',default='build/litebird')
    args=parser.parse_args()
    binary=str(Path(args.binary).resolve())
    directory=ROOT/'build/656-render';directory.mkdir(parents=True,exist_ok=True)
    common='body{margin:0;background:white}div{font:20px Test;line-height:20px;color:black}'
    # The base default includes U+20 so all composite cases use Ahem's metrics.
    base='@font-face{font-family:Test;src:'+source('narrow')+'}'
    cases=[
        ('single',base+'@font-face{font-family:Test;src:'+source('wide')+';unicode-range:U+58}',80),
        ('wildcard',base+'@font-face{font-family:Test;src:'+source('wide')+';unicode-range:U+5?}',100),
        ('interval',base+'@font-face{font-family:Test;src:'+source('wide')+';unicode-range:U+58-58}',80),
        ('overlap',base+'@font-face{font-family:Test;src:'+source('wide')+';unicode-range:U+58-59}'+'@font-face{font-family:Test;src:'+source('narrow')+';unicode-range:U+58}',80),
        ('missing-cmap',base+'@font-face{font-family:Test;src:'+source('missing')+';unicode-range:U+58}',60),
        ('no-match',base+'@font-face{font-family:Test;src:'+source('wide')+';unicode-range:U+FFFF}',60),
        ('invalid-after-valid',base+'@font-face{font-family:Test;src:'+source('wide')+';unicode-range:U+58;unicode-range:U+110000}',80),
        ('list-fallback','@font-face{font-family:Next;src:'+source('narrow')+'}'+'@font-face{font-family:Test;src:'+source('wide')+';unicode-range:U+58}'+'div{font-family:Test,Next}',80),
    ]
    failures=0
    for name,css,advance in cases:
        html=directory/(name+'.html'); png=directory/(name+'.png')
        html.write_text('<!doctype html><style>'+common+css+'</style><div>XYX</div>')
        subprocess.run([binary,'--render-png',str(png),str(html)],capture_output=True,check=True,timeout=30)
        image=read_png(png)
        black=[(x,y) for y in range(image.height) for x in range(image.width) if image.at(x,y)==(0,0,0,255)]
        # Each fixture retains Ahem's 20x20 glyph outline. Three glyphs make
        # the middle advance observable too, not just the first character's.
        expected_ink=advance
        actual=max(x for x,y in black)-min(x for x,y in black)+1 if black else 0
        area=len(black)
        ok=actual==expected_ink and area==1200
        print(f'{name}: ink width={actual} expected={expected_ink}, black area={area} expected=1200: {"PASS" if ok else "FAIL"}')
        failures+=not ok
    print(f'unicode-range real CLI: {len(cases)-failures}/{len(cases)} cases pass')
    return bool(failures)


if __name__=='__main__':
    raise SystemExit(main())
