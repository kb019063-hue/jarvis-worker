#!/usr/bin/env python3
"""Compare all rendered pixels for a block-canvas page with Chromium.

Requires Pillow and the browser installed by tools/watch/chrome.sh.
python3 tests/layout/check_1233.py --old /tmp/1233-old/build/litebird --current build/litebird
"""
import argparse
import os
from pathlib import Path
import subprocess
import tempfile
from PIL import Image

root = Path(__file__).resolve().parents[2]
parser = argparse.ArgumentParser()
parser.add_argument('--old', required=True, type=Path)
parser.add_argument('--current', required=True, type=Path)
a = parser.parse_args()
page = root / 'tests/layout/1233-canvas-pixels.html'
env = dict(os.environ, NODE_PATH=str(root / 'build/reference/node_modules'),
           LD_LIBRARY_PATH=str(root / 'build/reference/lib/lib') + ':' + os.environ.get('LD_LIBRARY_PATH', ''))
with tempfile.TemporaryDirectory(prefix='canvas-pixels-') as directory:
    tmp = Path(directory)
    subprocess.run(['node', str(root / 'tests/canvas/1001-browser-pixels.cjs'), str(page), str(tmp / 'browser.png')], check=True, env=env)
    for label, binary in [('old', a.old), ('current', a.current)]:
        subprocess.run([str(binary.resolve()), '--render-png', str(tmp / (label + '.png')), str(page)], check=True)
    images = [Image.open(tmp / (label + '.png')).convert('RGBA') for label in ('browser', 'old', 'current')]
    assert all(im.size == (800, 600) for im in images)
    values = list(zip(*(im.getdata() for im in images)))
    old_wrong = sum(b != o for b, o, c in values)
    current_wrong = sum(b != c for b, o, c in values)
    mended = sum(b != o and b == c for b, o, c in values)
    lost = sum(b == o and b != c for b, o, c in values)
    print(f'{len(values)} pixels: old wrong {old_wrong}, current wrong {current_wrong}, mended {mended}, lost {lost}')
    assert current_wrong == 0 and lost == 0
