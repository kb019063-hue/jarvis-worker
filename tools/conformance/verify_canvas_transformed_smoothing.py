#!/usr/bin/env python3
"""Independent area-integration oracle for transformed canvas image sampling."""
import argparse
import json
import math
import subprocess

JS = r'''
var src=document.createElement('canvas');src.width=9;src.height=9;var s=src.getContext('2d');
for(var y=0;y<9;y++)for(var x=0;x<9;x++){s.fillStyle=(x+y)%2?'black':'white';s.fillRect(x,y,1,1)}
var out=[];
for(var mode=0;mode<3;mode++)for(var q=0;q<3;q++){
 var c=document.createElement('canvas');c.width=5;c.height=5;var g=c.getContext('2d');
 g.imageSmoothingQuality=['low','medium','high'][q];
 if(mode===0){g.translate(1,1);g.drawImage(src,0,0,3,3)}
 if(mode===1){g.translate(1,1);g.scale(1/3,1/3);g.drawImage(src,0,0)}
 if(mode===2){g.translate(4,1);g.scale(-1,1);g.drawImage(src,0,0,3,3)}
 var d=g.getImageData(1,1,3,3).data,a=[];for(var i=0;i<d.length;i+=4)a.push(d[i]);out.push(a);
}
console.log(JSON.stringify(out));
'''


def expected(quality):
    # Each output cell corresponds to a 3 by 3 square in the checkerboard.
    # Integrate overlap areas directly, without using the engine's samplers.
    result = []
    for y in range(3):
        for x in range(3):
            if quality == 0:
                value = 255 if (3*x+1+3*y+1) % 2 == 0 else 0
            else:
                total = sum(255 if (sx+sy) % 2 == 0 else 0
                            for sy in range(3*y, 3*y+3)
                            for sx in range(3*x, 3*x+3))
                value = math.floor(total/9 + .5)
            result.append(value)
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--binary', default='build/litebird')
    args = parser.parse_args()
    run = subprocess.run([args.binary, '--run-js', JS], text=True, capture_output=True, check=True, timeout=60)
    actual = json.loads(run.stdout.strip().splitlines()[-1])
    if len(actual) != 9:
        raise SystemExit('wrong case count')
    bad = 0
    for i, pixels in enumerate(actual):
        want = expected(i % 3)
        if pixels != want:
            print(f'case {i}: expected {want}, got {pixels}')
            bad += 1
    print(f'{9-bad}/9 independent area and point-sampling cases passed')
    return bool(bad)

if __name__ == '__main__':
    raise SystemExit(main())
