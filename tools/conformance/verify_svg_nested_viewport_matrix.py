#!/usr/bin/env python3
"""Compare attached nested SVG, child and ancestor boxes with Chromium.

Uses the pinned browser setup documented in Phase 433. The same matrix and
mutation script run in both engines; mismatched answers return nonzero.
"""
import argparse
import json
import os
from pathlib import Path
import subprocess
import tempfile
from verify_svg_bbox import BROWSER, ROOT

VIEWPORTS = {
    'plain': 'x="2" y="3" width="20" height="10"',
    'percent': 'x="10%" y="20%" width="50%" height="50%"',
    'implicit': '',
    'meet': 'x="2" y="3" width="20" height="10" viewBox="0 0 10 10"',
    'none': 'x="2" y="3" width="20" height="10" viewBox="0 0 10 10" preserveAspectRatio="none"',
    'slice': 'x="2" y="3" width="20" height="10" viewBox="0 0 10 10" preserveAspectRatio="xMaxYMax slice"',
    'offset': 'x="2" y="3" width="20" height="10" viewBox="10 20 10 10"',
    'transform': 'x="2" y="3" width="20" height="10" transform="translate(11,13)"',
    'zero-width': 'x="2" y="3" width="0" height="10"',
    'zero-height': 'x="2" y="3" width="20" height="0"',
    'negative-width': 'x="2" y="3" width="-1" height="10"',
    'vb-zero': 'x="2" y="3" width="0" height="10" viewBox="0 0 10 10"',
}
SHAPES = {
    'rect': '<rect id="r--{id}" x="1" y="2" width="3" height="4"/>',
    'percent': '<rect id="r--{id}" x="10%" y="20%" width="30%" height="40%"/>',
    'point-origin': '<path id="r--{id}" d="M0 0"/>',
    'point-away': '<path id="r--{id}" d="M2 3"/>',
    'line-zero': '<line id="r--{id}" x1="1" y1="2" x2="1" y2="2"/>',
    'union': '<rect id="r--{id}" x="1" y="2" width="0" height="4"/><rect x="10" y="10" width="4" height="5"/>',
    'degenerate': '<rect id="r--{id}" x="1" y="2" width="0" height="4"/>',
    'transformed': '<rect id="r--{id}" x="1" y="2" width="3" height="4" transform="translate(5 6)"/>',
    'subsvg': '<svg x="20%" y="10%" width="50%" height="50%" viewBox="0 0 5 5" preserveAspectRatio="none"><rect id="r--{id}" x="1" y="2" width="3" height="2"/></svg>',
    'subsvg-plain': '<svg x="20%" y="10%" width="50%" height="50%"><rect id="r--{id}" x="10%" y="20%" width="30%" height="40%"/></svg>',
    'deep': '<g transform="translate(1 2)"><rect id="r--{id}" x="1" y="2" width="3" height="4"/></g>',
}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--binary', default='build/litebird')
    args = parser.parse_args()
    cells, ids = [], []
    for v, attr in VIEWPORTS.items():
        for shape, content in SHAPES.items():
            ident = v+'--'+shape
            cells.append(f'<svg id="root--{ident}" width="200" height="100" viewBox="0 0 20 10"><g id="g--{ident}"><svg id="s--{ident}" {attr}>' +
                         content.format(id=ident) + '</svg></g></svg>')
            ids.extend([f'root--{ident}',f'g--{ident}',f's--{ident}',f'r--{ident}'])
    html = '<!doctype html>'+''.join(cells)
    mutations = ['mut-width','mut-height','mut-viewbox','mut-x','mut-child','mut-zero','mut-transform']
    script = '''var ids=%s,out=[];
for(var i=0;i<ids.length;i++) { try {var b=document.getElementById(ids[i]).getBBox();
out.push('PROBE '+ids[i]+': '+JSON.stringify([b.x,b.y,b.width,b.height].map(function(v){return Math.round(v*1000)/1000;})));
} catch(e) {out.push('PROBE '+ids[i]+': THROWS '+e.name);} }
function P(name, node) { var b=node.getBBox();out.push('PROBE '+name+': '+JSON.stringify([b.x,b.y,b.width,b.height].map(function(v){return Math.round(v*1000)/1000;}))); }
var s=document.getElementById('s--plain--percent'),g=document.getElementById('g--plain--percent'),r=document.getElementById('r--plain--percent');
s.setAttribute('width','50%%');P('mut-width',g);
s.setAttribute('height','50%%');P('mut-height',g);
s.setAttribute('viewBox','0 0 5 5');P('mut-viewbox',g);
s.setAttribute('x','4');P('mut-x',g);
r.setAttribute('width','60%%');P('mut-child',g);
s.setAttribute('width','0');P('mut-zero',g);
s.setAttribute('transform','translate(50 50)');P('mut-transform',g);
console.log(out.join('\\n'));''' % json.dumps(ids)
    with tempfile.TemporaryDirectory(prefix='svg-nested-box-') as tmp:
        page, js = Path(tmp)/'page.html', Path(tmp)/'probe.js'
        page.write_text(html); js.write_text(script)
        env = dict(os.environ, NODE_PATH=str(ROOT/'build/svg-oracle/node_modules'),
                   LD_LIBRARY_PATH=str(ROOT/'build/svg-oracle/runtime/lib')+':'+os.environ.get('LD_LIBRARY_PATH',''),
                   SVG_HTML_FILE=str(page), SVG_SCRIPT_FILE=str(js))
        code = BROWSER.replace('process.env.SVG_HTML', "require('fs').readFileSync(process.env.SVG_HTML_FILE,'utf8')")
        code = code.replace('process.env.SVG_SCRIPT', "require('fs').readFileSync(process.env.SVG_SCRIPT_FILE,'utf8')")
        browser = subprocess.run(['node','-e',code], cwd=ROOT, env=env, capture_output=True, text=True, timeout=60, check=True)
        expected = json.loads(browser.stdout)
        run = subprocess.run([str(ROOT/args.binary),'--run-script',str(js),str(page)], cwd=ROOT, capture_output=True, text=True, timeout=120, check=True)
    actual = [line[6:] if line.startswith('PROBE ') else line for line in run.stdout.splitlines()]
    n = len(ids) + len(mutations)
    if len(expected)!=n or len(actual)!=n:
        print('Invalid result counts:',len(expected),len(actual),'expected',n);return 1
    failures = 0
    for e,a in zip(expected,actual):
        if e!=a:
            failures += 1
            print('FAIL expected:',e,'\n     actual: ',a)
    print(f'SVG nested viewport: {n-failures}/{n} match Chromium')
    return int(failures != 0)

if __name__ == '__main__':
    raise SystemExit(main())
