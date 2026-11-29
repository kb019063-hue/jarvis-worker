#!/usr/bin/env python3
"""Compare full pixel tiles for referenced SVG viewports against Chromium.

Uses the browser installation documented in Phase 433. Avoids antialiasing
ambiguity by using axis-aligned rectangles and integer-scale transforms.
"""
import argparse
import os
from pathlib import Path
import subprocess
import tempfile
from verify_svg_bbox import ROOT
from render_check import read_png

TARGETS = {
    'viewbox': 'x="2" y="3" width="20" height="10" viewBox="0 0 10 10" preserveAspectRatio="none"',
    'meet': 'x="2" y="3" width="20" height="10" viewBox="0 0 10 10"',
    'plain': 'x="2" y="3" width="20" height="10"',
    'percentage': 'x="10%" y="10%" width="50%" height="50%"',
    'implicit': 'viewBox="0 0 10 10" preserveAspectRatio="none"',
}
CONTENTS = {
    'whole': ('', '<rect width="100%" height="100%" fill="#00ff00"/>', ''),
    'inherited': ('fill="#00ff00"', '<rect x="10%" y="20%" width="50%" height="40%"/>', ''),
    'override': ('fill="#ff0000"', '<g transform="translate(2,2)"><rect width="50%" height="50%"/></g>', 'fill="#00ff00"'),
}
USES = {
    'default': '', 'wide': 'width="40" height="20"',
    'width': 'width="40"', 'height': 'height="20"',
    'square': 'width="20" height="20"', 'percent': 'width="50%" height="50%"',
    'zero-width': 'width="0" height="20"', 'zero-height': 'width="40" height="0"',
    'negative-width': 'width="-1" height="20"', 'negative-height': 'width="40" height="-1"',
}
BROWSER = r'''
const p=require('puppeteer-core'),c=require('@sparticuz/chromium'),fs=require('fs');
(async()=>{let b=await p.launch({executablePath:await c.executablePath(),args:c.args,headless:true});
try {let page=await b.newPage();await page.setViewport({width:800,height:600});
await page.setContent(fs.readFileSync(process.env.SVG_HTML_FILE,'utf8'));
await page.screenshot({path:process.env.SVG_PNG,omitBackground:true});}
finally {await b.close();}})().catch(e=>{console.error(e);process.exit(1)});
'''


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--binary', default='build/litebird')
    parser.add_argument('--target-transform', action='store_true', help='also probe the separately open target-transform mismatch')
    args = parser.parse_args()
    total = failures = 0
    with tempfile.TemporaryDirectory(prefix='svg-paint-matrix-') as tmp:
        page, browser_png, actual_png = (Path(tmp)/p for p in ('page.html', 'browser.png', 'litebird.png'))
        env = dict(os.environ, NODE_PATH=str(ROOT/'build/svg-oracle/node_modules'),
                   LD_LIBRARY_PATH=str(ROOT/'build/svg-oracle/runtime/lib') + ':' + os.environ.get('LD_LIBRARY_PATH', ''),
                   SVG_HTML_FILE=str(page), SVG_PNG=str(browser_png))
        for content_name, (target_style, content, use_style) in CONTENTS.items():
            if args.target_transform and content_name == 'inherited':
                target_style += ' transform="translate(4,6)"'
            sources, cells, names = [], [], []
            for t, attrs in TARGETS.items():
                sources.append(f'<svg id="src-{t}" {attrs} {target_style}>{content}</svg>')
                for u, use_attrs in USES.items():
                    i = len(names); x, y = (i % 10)*80, (i // 10)*100
                    cells.append(f'<svg x="{x}" y="{y}" width="80" height="100" viewBox="0 0 80 100"><use href="#src-{t}" {use_style} {use_attrs}/></svg>')
                    names.append(f'{content_name}/{t}/{u}')
            html = ('<!doctype html><style>body{margin:0}</style>'
                    '<svg width="800" height="500" viewBox="0 0 800 500"><defs>' +
                    ''.join(sources) + '</defs>' + ''.join(cells) + '</svg>')
            page.write_text(html)
            subprocess.run(['node','-e',BROWSER], cwd=ROOT, env=env, check=True, timeout=60)
            subprocess.run([str(ROOT/args.binary),'--render-png',str(actual_png),str(page)], cwd=ROOT,
                           check=True, timeout=120, capture_output=True, text=True)
            expected, actual = read_png(browser_png), read_png(actual_png)
            for i, name in enumerate(names):
                x, y = (i % 10)*80, (i // 10)*100
                diff = sum((expected.at(xx, yy) if expected.at(xx, yy)[3] else (255,255,255,255)) != actual.at(xx, yy)
                           for yy in range(y, y+100) for xx in range(x, x+80))
                total += 1
                if diff:
                    failures += 1
                    print(f'FAIL {name}: {diff}/8000 pixels differ')
        print(f'SVG use viewport paint matrix: {total-failures}/{total} tiles match Chromium exactly')
        return int(failures != 0)

if __name__ == '__main__':
    raise SystemExit(main())
