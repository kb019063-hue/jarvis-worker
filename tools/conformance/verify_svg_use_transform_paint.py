#!/usr/bin/env python3
"""Compare use target and descendant transforms as full Chromium pixel tiles.

Install the pinned browser as in Phase 433. Each cell is an attached SVG,
with integer-aligned shapes/transforms to avoid antialiasing ambiguity.
"""
import argparse
import os
from pathlib import Path
import subprocess
import tempfile
from render_check import read_png
from verify_svg_bbox import ROOT
from verify_svg_use_viewport_paint_matrix import BROWSER

CASES = [
    ('svg-translate', '<svg id="src" width="20" height="20" transform="translate(10 10)"><rect width="10" height="10" fill="lime"/></svg>', '<use href="#src"/>'),
    ('svg-scale', '<svg id="src" width="20" height="20" transform="scale(2)"><rect width="10" height="10" fill="lime"/></svg>', '<use href="#src"/>'),
    ('svg-matrix', '<svg id="src" width="20" height="20" transform="matrix(1 0 0 1 10 10)"><rect width="10" height="10" fill="lime"/></svg>', '<use href="#src"/>'),
    ('svg-use-transform', '<svg id="src" width="20" height="20" transform="translate(10 10)"><rect width="10" height="10" fill="lime"/></svg>', '<use href="#src" transform="translate(20 10)"/>'),
    ('svg-use-position', '<svg id="src" x="3" y="4" width="20" height="20" transform="translate(10 10)"><rect width="10" height="10" fill="lime"/></svg>', '<use href="#src" x="20" y="10"/>'),
    ('svg-child-transform', '<svg id="src" width="30" height="30" transform="translate(10 10)"><rect x="1" y="2" width="10" height="10" transform="translate(6 7)" fill="lime"/></svg>', '<use href="#src"/>'),
    ('svg-group-transform', '<svg id="src" width="30" height="30" transform="translate(10 10)"><g transform="translate(6 7)"><rect width="10" height="10" fill="lime"/></g></svg>', '<use href="#src"/>'),
    ('svg-nested-transform', '<svg id="src" width="30" height="30"><svg width="20" height="20" transform="translate(10 10)"><rect width="10" height="10" fill="lime"/></svg></svg>', '<use href="#src"/>'),
    ('rect-transform', '<rect id="src" width="10" height="10" transform="translate(10 10)" fill="lime"/>', '<use href="#src"/>'),
    ('group-transform', '<g id="src" transform="translate(10 10)"><rect width="10" height="10" fill="lime"/></g>', '<use href="#src"/>'),
    ('symbol-transform', '<symbol id="src" viewBox="0 0 20 20" transform="translate(10 10)"><rect width="10" height="10" fill="lime"/></symbol>', '<use href="#src" width="20" height="20"/>'),
    ('nested-use', '<svg id="src" width="20" height="20" transform="translate(10 10)"><rect width="10" height="10" fill="lime"/></svg><g id="middle"><use href="#src" x="5"/></g>', '<use href="#middle" x="5"/>'),
    ('ordinary-svg', '', '<svg x="3" y="4" width="20" height="20" transform="translate(10 10)"><rect width="10" height="10" fill="lime"/></svg>'),
    ('svg-viewbox-none', '<svg id="src" width="40" height="20" viewBox="0 0 20 20" preserveAspectRatio="none" transform="translate(10 10)"><rect width="10" height="10" fill="lime"/></svg>', '<use href="#src"/>'),
    ('svg-viewbox-meet', '<svg id="src" width="40" height="20" viewBox="0 0 20 20" transform="scale(2)"><rect width="10" height="10" fill="lime"/></svg>', '<use href="#src"/>'),
    ('svg-parent-group', '<svg id="src" width="20" height="20" transform="translate(10 10)"><rect width="10" height="10" fill="lime"/></svg>', '<g transform="translate(30 20)"><use href="#src"/></g>'),
    ('svg-child-scale', '<svg id="src" width="30" height="30" transform="translate(10 10)"><rect width="10" height="10" transform="scale(2)" fill="lime"/></svg>', '<use href="#src"/>'),
    ('svg-rotate', '<svg id="src" width="20" height="20" transform="rotate(90)"><rect width="10" height="10" fill="lime"/></svg>', '<use href="#src" x="30"/>'),
    ('ordinary-nested-in-group', '', '<g transform="translate(30 20)"><svg x="3" y="4" width="20" height="20" transform="translate(10 10)"><rect width="10" height="10" fill="lime"/></svg></g>'),

]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--binary', default='build/litebird')
    args = parser.parse_args()
    cells = []
    for i, (_, defs, content) in enumerate(CASES):
        x, y = i % 8 * 100, i // 8 * 100
        cells.append(f'<svg x="{x}" y="{y}" width="100" height="100" viewBox="0 0 100 100"><defs>{defs}</defs>{content}</svg>')
    # Ids are document-wide, not scoped to each <svg>.
    for i in range(len(cells)):
        cells[i] = cells[i].replace('id="src"', f'id="src{i}"').replace('#src"', f'#src{i}"').replace('id="middle"', f'id="middle{i}"').replace('#middle"', f'#middle{i}"')
    html = '<!doctype html><style>body{margin:0}</style><svg width="800" height="300">'+''.join(cells)+'</svg>'
    with tempfile.TemporaryDirectory(prefix='svg-use-transforms-') as tmp:
        page, expected_path, actual_path = (Path(tmp)/p for p in ('page.html', 'browser.png', 'litebird.png'))
        page.write_text(html)
        env = dict(os.environ, NODE_PATH=str(ROOT/'build/svg-oracle/node_modules'),
                   LD_LIBRARY_PATH=str(ROOT/'build/svg-oracle/runtime/lib')+':'+os.environ.get('LD_LIBRARY_PATH', ''),
                   SVG_HTML_FILE=str(page), SVG_PNG=str(expected_path))
        subprocess.run(['node','-e',BROWSER], cwd=ROOT, env=env, timeout=60, check=True)
        subprocess.run([str(ROOT/args.binary),'--render-png',str(actual_path),str(page)], cwd=ROOT,
                       capture_output=True, text=True, timeout=120, check=True)
        expected, actual = read_png(expected_path), read_png(actual_path)
        failures = 0
        for i, (name, _, _) in enumerate(CASES):
            x, y = i % 8 * 100, i // 8 * 100
            diff = sum((expected.at(xx, yy) if expected.at(xx, yy)[3] else (255,255,255,255)) != actual.at(xx, yy)
                       for yy in range(y,y+100) for xx in range(x,x+100))
            if diff:
                failures += 1
                print(f'FAIL {name}: {diff}/10000 pixels differ')
        print(f'SVG use transforms: {len(CASES)-failures}/{len(CASES)} tiles match Chromium exactly')
        return int(failures != 0)

if __name__ == '__main__':
    raise SystemExit(main())
