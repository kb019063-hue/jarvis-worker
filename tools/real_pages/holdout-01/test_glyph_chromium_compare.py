#!/usr/bin/env python3
"""Exercise equality, one-level regression and invalid screenshot controls."""
import subprocess
import sys
import tempfile
from pathlib import Path
import freetype
from PIL import Image
from glyph_coverage_oracle import reference

here = Path(__file__).resolve().parent
font = here.parents[2] / 'tests/wpt/fonts/Ahem.ttf'
assert font.exists()
_, mask = reference(freetype.Face(str(font)), ord('H'), 13)
assert mask
with tempfile.TemporaryDirectory() as temp:
    path = Path(temp) / 'test.png'
    image = Image.new('RGBA', (100, 100), (255,255,255,255))
    for (x, y), value in mask.items():
        image.putpixel((x+10,y+40), (255-value,)*3+(255,))
    def check(expected):
        image.save(path)
        got = subprocess.run([sys.executable, str(here/'glyph_chromium_compare.py'), str(font), str(path)], capture_output=True)
        assert got.returncode == expected, (got.returncode, got.stdout, got.stderr)
    check(0)
    image.putpixel((99,99), (254,254,254,255))
    check(1)
    image.putpixel((99,99), (254,255,255,255))
    check(2)
    image.putpixel((99,99), (255,255,255,254))
    check(2)
    image = Image.new('RGBA', (1,1), (255,255,255,255))
    check(2)
print('Chromium glyph comparator controls pass')
