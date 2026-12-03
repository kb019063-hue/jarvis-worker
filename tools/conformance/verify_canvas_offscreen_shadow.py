#!/usr/bin/env python3
"""Compare sharp, integral off-canvas rectangle shadows with Skia canvas.

npm install --prefix build/canvas-oracle @napi-rs/canvas
NODE_PATH=$PWD/build/canvas-oracle/node_modules python3 tools/conformance/verify_canvas_offscreen_shadow.py
The oracle is Skia, not a browser. RGBA output is compared pixel by pixel.
"""
import argparse
import json
from pathlib import Path
import subprocess

SCRIPT = r'''
function ctx(off){var c=off?new OffscreenCanvas(20,16):document.createElement('canvas');c.width=20;c.height=16;return c.getContext('2d');}
var cases=[
 [-8,3,4,4,10,0,1,1,0], [22,3,4,4,-10,0,1,1,0],
 [3,-8,4,4,0,10,0.5,0.5,0], [3,18,4,4,0,-10,1,1,0],
 [-3,3,7,4,5,0,1,1,0], [-8,-7,5,5,10,9,1,1,0],
 [-4,3,-4,4,10,0,1,1,0], [-8,3,4,4,10,0,1,1,1],
 [0,0,4,4,8,0,1,1,0], [100000,3,4,4,-99990,0,1,1,0],
 [-8,3,4,4,5,0,1,1,0], [-8,3,4,4,10,0,0,1,0],
 [-8,3,4,4,10,0,0.5,1,0], [-8,3,4,4,10,0,1,1,2],
 [-3,3,7,4,5,0,0.5,0.5,2], [-8,-8,4,4,10,10,1,1,2],
 [2,3,4,4,10,0,1,1,0], [12,3,4,4,-10,0,1,1,0],
 [3,1,4,4,0,8,0.5,0.5,0], [2,3,4,4,10,0,1,1,1],
 [2,3,4,4,10,0,0.5,1,2], [2,3,7,4,5,0,1,1,0]
];
var out=[];
for(var off=0;off<2;off++) for(var j=0;j<cases.length;j++){
 var t=cases[j],g=ctx(off); if(t[8]===2){g.fillStyle='lime';g.fillRect(0,0,20,16);}
 if(t[8]===1){g.beginPath();g.rect(4,0,2,16);g.clip();}
 g.shadowColor='red';g.shadowOffsetX=t[4];g.shadowOffsetY=t[5];g.globalAlpha=t[6];
 g.fillStyle=t[7]===0.5?'rgba(0,0,255,0.5)':'blue';g.fillRect(t[0],t[1],t[2],t[3]);
 out.push(Array.from(g.getImageData(0,0,20,16).data));
}
// Other rendering paths claimed by the general capture: integer-aligned,
// sharp opaque geometry avoids rasterization differences between engines.
for(var off=0;off<2;off++) for(var j=0;j<6;j++){
 var g=ctx(off);g.shadowColor='red';g.shadowOffsetX=10;g.fillStyle='blue';g.strokeStyle='blue';
 if(j===0){g.translate(-8,3);g.fillRect(0,0,4,4)}
 if(j===1){g.beginPath();g.rect(-8,3,4,4);g.fill()}
 if(j===2){g.beginPath();g.rect(-8,3,4,4);g.lineWidth=2;g.stroke()}
 if(j===3){var c=document.createElement('canvas');c.width=20;c.height=16;var source=c.getContext('2d');source.fillStyle='blue';source.fillRect(0,0,4,4);g.drawImage(c,-8,3)}
 if(j===4){g.shadowOffsetX=-10;g.beginPath();g.rect(22,3,4,4);g.fill()}
 if(j===5){g.shadowOffsetX=10;g.shadowOffsetY=10;g.beginPath();g.rect(-8,-7,4,4);g.fill()}
 out.push(Array.from(g.getImageData(0,0,20,16).data));
}
// For blur, compare each engine's own off-canvas rendering to a larger
// translated canvas, rather than assuming Skia's blur kernel is identical.
for(var off=0;off<2;off++) for(var blur=1;blur<=4;blur++){
 var small=ctx(off),largeCanvas=off?new OffscreenCanvas(120,116):document.createElement('canvas');
 largeCanvas.width=120;largeCanvas.height=116;var large=largeCanvas.getContext('2d');
 small.shadowColor='red';large.shadowColor='red';small.shadowBlur=blur;large.shadowBlur=blur;
 small.shadowOffsetX=10;large.shadowOffsetX=10;small.fillRect(-8,3,4,4);large.fillRect(42,53,4,4);
 var a=small.getImageData(0,0,20,16).data,b=large.getImageData(50,50,20,16).data,same=true;
 for(var i=0;i<a.length;i++)if(a[i]!==b[i])same=false;
 out.push([same]);
}
console.log(JSON.stringify(out));
'''
NODE = "const {createCanvas}=require('@napi-rs/canvas');global.document={createElement:()=>createCanvas(20,16)};global.OffscreenCanvas=function(w,h){return createCanvas(w,h)};\n" + SCRIPT


def run(cmd):
    result = subprocess.run(cmd, capture_output=True, text=True, check=True, timeout=60)
    return json.loads(result.stdout.strip().splitlines()[-1])


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--binary', default='build/litebird')
    args = p.parse_args()
    expected = run(['node', '-e', NODE])
    actual = run([str(Path(args.binary).resolve()), '--run-js', SCRIPT])
    if len(expected) != len(actual):
        raise SystemExit('different result counts')
    if any(v != [True] for v in expected[-8:]):
        raise SystemExit('Skia translated-blur self-check failed')
    bad = 0
    for i, (e, a) in enumerate(zip(expected, actual)):
        if e != a:
            bad += 1
            if len(e) == 1:
                print('case', i, 'translated-blur equality: Skia', e[0], 'Litebird', a[0])
            else:
                diffs = [(n//4%20,n//4//20,n%4,x,y) for n,(x,y) in enumerate(zip(e,a)) if x != y]
                print('case',i,'first channel differences',diffs[:5], 'count',len(diffs))
    print(f'{len(actual)-bad}/{len(actual)} pixel and translated-blur cases agree with Skia')
    return bool(bad)


if __name__ == '__main__':
    raise SystemExit(main())
