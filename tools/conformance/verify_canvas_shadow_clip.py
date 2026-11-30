#!/usr/bin/env python3
"""Compare sharp shadow clipping with independent Skia (@napi-rs/canvas).

npm install --prefix build/canvas-oracle @napi-rs/canvas
NODE_PATH=$PWD/build/canvas-oracle/node_modules python3 tools/conformance/verify_canvas_shadow_clip.py
Skia is not a browser. The oracle covers integer rectangles and offsets; it
uses the same Skia surface for its HTML and Offscreen equivalents. It excludes
blur and fractional clip edges, whose rasterization can differ by backend.
"""
import argparse
import json
from pathlib import Path
import subprocess

SCRIPT = r'''
function make(off){var c=off?new OffscreenCanvas(32,16):document.createElement('canvas');
  c.width=32;c.height=16;return c.getContext('2d');}
var out=[];
var cases=[
 // clip x,y,w,h; rectangle x,y,w,h; offset x,y
 [12,0,8,12,2,2,4,4,10,0], [0,0,10,12,12,2,4,4,-10,0],
 [0,8,15,5,2,2,4,4,0,7], [8,0,12,16,6,2,8,4,6,3],
 [2,2,10,6,2,2,10,6,5,0], [2,2,10,6,14,2,4,4,5,0],
 [0,0,32,16,2,2,4,4,10,0], [22,2,6,8,4,2,6,6,18,0]
];
for(var off=0;off<2;off++)for(var i=0;i<cases.length;i++)for(var a=0;a<2;a++){
 var c=cases[i],g=make(off);g.beginPath();g.rect(c[0],c[1],c[2],c[3]);g.clip();
 g.shadowColor='red';g.shadowOffsetX=c[8];g.shadowOffsetY=c[9];
 g.fillStyle=a?'rgba(0,0,255,0.5)':'blue';g.fillRect(c[4],c[5],c[6],c[7]);
 var d=g.getImageData(0,0,32,16).data;var alpha=[];
 for(var k=3;k<d.length;k+=4)alpha.push(d[k]);out.push(alpha);
}
console.log(JSON.stringify(out));
'''
NODE = '''const {createCanvas}=require('@napi-rs/canvas');
global.document={createElement:()=>createCanvas(32,16)};
global.OffscreenCanvas=function(w,h){return createCanvas(w,h);};
''' + SCRIPT


def run(cmd):
    proc = subprocess.run(cmd, text=True, capture_output=True, check=True)
    return json.loads(proc.stdout.strip().splitlines()[-1])


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--binary', default='build/litebird')
    args = p.parse_args()
    expected = run(['node', '-e', NODE])
    actual = run([str(Path(args.binary).resolve()), '--run-js', SCRIPT])
    if len(expected) != len(actual):
        raise SystemExit('different case counts')
    failures = 0
    for i, (e, a) in enumerate(zip(expected, actual)):
        if len(e) != len(a):
            raise SystemExit(f'different pixel counts in case {i}')
        differences = [(j % 32, j // 32, x, y)
                       for j, (x, y) in enumerate(zip(e, a)) if x != y]
        if differences:
            failures += 1
            print(f'case {i}: {len(differences)} different pixels: {differences[:5]}')
    print(f'{len(actual)-failures}/{len(actual)} cases agree with Skia ({len(actual)*512} alpha pixels)')
    return bool(failures)


if __name__ == '__main__':
    raise SystemExit(main())
