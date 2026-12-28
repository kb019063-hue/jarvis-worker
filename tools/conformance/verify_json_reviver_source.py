#!/usr/bin/env python3
"""Compare source-record scenarios against Node, and time plain JSON.parse.

Node 22 has a known asymmetric signed-zero source discrepancy; it is not an
oracle for that case. The C++ suite tests the ECMA-262 SameValue rule instead.
Timing is illustrative, not a pass/fail performance threshold.
"""
import argparse
import json
import statistics
import subprocess
import time
from pathlib import Path

PROBES = r'''
var out=[];
function test(text,fn){var a=[];JSON.parse(text,function(k,v,c){if(fn)fn.call(this,k,v);a.push([k,typeof v,typeof v==='object'?'obj':v,c.source===undefined?'absent':c.source]);return v});out.push(a)}
test('{"x":1.00,"x":2e0,"x":3.000}');
test('{"a":0,"b":1.00}',function(k,v){if(k==='a')this.b=1});
test('{"a":0,"b":1.00}',function(k,v){if(k==='a')delete this.b});
test('{"a":0,"b":1.00}',function(k,v){if(k==='a')Object.defineProperty(this,'b',{get:function(){return 1},configurable:true})});
test('{"a":0,"b":{"x":1.00}}',function(k,v){if(k==='a')this.b={x:1}});
test('{"a":0,"b":[1.00]}',function(k,v){if(k==='a')this.b[0]=1});
test('{"a":0,"b":{"x":1.00},"b":{"x":2.00}}');
test('{"a":0,"b":1.00}',function(k,v){if(k==='a')Object.defineProperty(this,'b',{value:1,enumerable:false,configurable:true})});
console.log(JSON.stringify(out));
'''
BENCH = r'''
var piece='"abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789abcd"';
var text='['+(piece+',').repeat(100000)+piece+']';
for(var i=0;i<5;i++){var a=JSON.parse(text);if(a.length!==100001)throw Error('wrong');}
console.log('ok');
'''


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--binary', default='build/litebird')
    p.add_argument('--benchmark', action='store_true')
    args = p.parse_args()
    exe = str(Path(args.binary).resolve())
    def run(cmd):
        return subprocess.run(cmd, capture_output=True, text=True, check=True, timeout=60).stdout.strip()
    reference = json.loads(run(['node', '-e', PROBES]))
    actual = json.loads(run([exe, '--run-js', PROBES]))
    bad = sum(e != a for e, a in zip(reference, actual)) + abs(len(reference)-len(actual))
    for i, (e, a) in enumerate(zip(reference, actual)):
        if e != a:
            print(f'case {i}: expected {e!r}, got {a!r}')
    print(f'{len(reference)-bad}/{len(reference)} source scenarios agree with Node')
    if args.benchmark:
        times = []
        for _ in range(7):
            start = time.monotonic()
            if run([exe, '--run-js', BENCH]) != 'ok':
                raise RuntimeError('benchmark result mismatch')
            times.append(time.monotonic() - start)
        print(f'plain parse: median {statistics.median(times):.3f}s over 7 processes; 5 parses of 100001 strings')
    return bool(bad)


if __name__ == '__main__':
    raise SystemExit(main())
