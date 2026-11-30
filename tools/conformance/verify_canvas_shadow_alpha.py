#!/usr/bin/env python3
"""Compare sharp Canvas shadow alpha with independent Skia (@napi-rs/canvas).

Install the oracle outside the source tree, for example:
  npm install --prefix build/canvas-oracle @napi-rs/canvas
  NODE_PATH=$PWD/build/canvas-oracle/node_modules python3 tools/conformance/verify_canvas_shadow_alpha.py
The reference is Skia, not a browser; text rasterization and blur are not
compared. Checks run with HTML canvas and OffscreenCanvas in Litebird; the
reference uses the same Skia canvas for both paths.
"""
import argparse
import json
import subprocess
from pathlib import Path

SCRIPT = r'''
function make(off) {
  var c=off ? new OffscreenCanvas(40,8) : document.createElement('canvas');
  c.width=40;c.height=8;return c.getContext('2d');
}
function alpha(g,x) {return g.getImageData(x,1,1,1).data[3];}
var out=[];
for(var off=0;off<2;off++) for(var i=0;i<4;i++) for(var j=0;j<3;j++) {
  var a=[0,0.25,0.5,1][i], ga=[0,0.5,1][j], g=make(off);
  var fill=g.createLinearGradient(0,0,40,0);
  fill.addColorStop(0,'rgba(0,255,0,'+a+')');
  fill.addColorStop(1,'rgba(0,255,0,'+a+')');
  g.fillStyle=fill;g.globalAlpha=ga;g.shadowColor='red';g.shadowOffsetX=20;
  g.fillRect(1,1,2,2);
  out.push([off,a,ga,alpha(g,1),alpha(g,21)]);
}
for(var off=0;off<2;off++) {
  var g=make(off);g.shadowColor='red';g.fillStyle='rgba(0,255,0,0.5)';
  g.fillRect(1,1,2,2);out.push(['zero-shadow',off,alpha(g,1)]);
  var g=make(off);var d=g.createImageData(1,1);d.data[0]=12;d.data[1]=34;
  d.data[2]=56;d.data[3]=255;g.shadowColor='red';g.shadowOffsetX=20;
  g.globalAlpha=0.25;g.translate(4,4);g.putImageData(d,1,1);
  out.push(['put',off,alpha(g,1),alpha(g,21),alpha(g,5)]);
}
console.log(JSON.stringify(out));
'''
NODE = '''const {createCanvas}=require('@napi-rs/canvas');
global.document={createElement:()=>createCanvas(40,8)};
global.OffscreenCanvas=function(w,h){return createCanvas(w,h);};
''' + SCRIPT


def run(cmd):
    p = subprocess.run(cmd, text=True, capture_output=True, check=True)
    return json.loads(p.stdout.strip().splitlines()[-1])


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--binary', default='build/litebird')
    args = parser.parse_args()
    reference = run(['node', '-e', NODE])
    actual = run([str(Path(args.binary).resolve()), '--run-js', SCRIPT])
    if len(reference) != len(actual):
        raise SystemExit('different result counts')
    failures = 0
    for expected, got in zip(reference, actual):
        if expected != got:
            print('DIFFER: expected', expected, 'got', got)
            failures += 1
    print(f'{len(actual) - failures}/{len(actual)} sharp-shadow probes agree with Skia')
    return 1 if failures else 0


if __name__ == '__main__':
    raise SystemExit(main())
