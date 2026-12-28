#!/usr/bin/env python3
"""Reproduce the still-open non-instanced nested SVG getBBox mismatch."""
import argparse
import json
import os
from pathlib import Path
import subprocess
import tempfile
from verify_svg_bbox import BROWSER, ROOT

HTML = '''<!doctype html><svg width="100" height="100"><g id="g">
<svg x="3" y="4" width="20" height="20" transform="translate(10 10)">
<rect width="10" height="10"/></svg></g></svg>'''
SCRIPT = '''var e=document.getElementById('g').getBBox();
console.log('PROBE box: '+JSON.stringify([e.x,e.y,e.width,e.height]));'''


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--binary', default='build/litebird')
    args = parser.parse_args()
    env = dict(os.environ, NODE_PATH=str(ROOT/'build/svg-oracle/node_modules'),
               LD_LIBRARY_PATH=str(ROOT/'build/svg-oracle/runtime/lib')+':'+os.environ.get('LD_LIBRARY_PATH', ''),
               SVG_HTML=HTML, SVG_SCRIPT=SCRIPT)
    browser = subprocess.run(['node','-e',BROWSER], cwd=ROOT, env=env, capture_output=True, text=True, timeout=60, check=True)
    expected = json.loads(browser.stdout)
    with tempfile.TemporaryDirectory(prefix='svg-nested-bbox-') as tmp:
        page, script = Path(tmp)/'page.html', Path(tmp)/'probe.js'
        page.write_text(HTML); script.write_text(SCRIPT)
        actual = subprocess.run([str(ROOT/args.binary),'--run-script',str(script),str(page)],
                                cwd=ROOT, capture_output=True, text=True, timeout=60, check=True)
    lines = [line[6:] for line in actual.stdout.splitlines() if line.startswith('PROBE ')]
    if len(expected) != 1 or len(lines) != 1:
        print('Invalid probe count', len(expected), len(lines)); return 1
    print('Chromium:', expected[0]); print('Litebird:', lines[0])
    return int(expected != lines)

if __name__ == '__main__':
    raise SystemExit(main())
