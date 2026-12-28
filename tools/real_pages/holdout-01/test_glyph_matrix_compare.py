#!/usr/bin/env python3
"""Exact matrix comparison and negative controls, using the vendored Ahem face."""
import json
import subprocess
import sys
import tempfile
from pathlib import Path
import freetype
from PIL import Image
from glyph_matrix_compare import CHARS, SIZES, PHASES, ft_glyph

here=Path(__file__).resolve().parent
font=here.parents[2]/'tests/wpt/fonts/Ahem.ttf'
face=freetype.Face(str(font))
image=Image.new('RGBA',(576,720),(255,255,255,255))
i=0
for ch in CHARS:
    for size in SIZES:
        for phase in PHASES:
            left,top=(i%12)*48,(i//12)*48
            for (x,y),value in ft_glyph(face,ord(ch),size,phase).items():
                image.putpixel((left+8+x,top+32+y),(255-value,)*3+(255,))
            i+=1
assert i==180
with tempfile.TemporaryDirectory() as d:
    path=Path(d)/'matrix.png'
    def check(want):
        image.save(path)
        proc=subprocess.run([sys.executable,str(here/'glyph_matrix_compare.py'),str(font),str(path)],capture_output=True,text=True)
        assert proc.returncode==want, (proc.returncode,proc.stderr)
        if want != 2:
            rows=json.loads(proc.stdout)['cases']
            assert len(rows)==180
            assert sum(r['different'] for r in rows)==(0 if want==0 else 1)
    check(0)
    image.putpixel((47,47),(254,254,254,255)); check(1)
    image.putpixel((47,47),(254,255,255,255)); check(2)
    image.putpixel((47,47),(255,255,255,254)); check(2)
    image=Image.new('RGBA',(1,1),(255,255,255,255)); check(2)
print('glyph matrix exact and negative controls pass')
