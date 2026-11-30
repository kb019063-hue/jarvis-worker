#!/usr/bin/env python3
"""Compare MessageChannel's sparse array packets with Node's implementation.

Runs the same script in Node and Litebird; no browser is claimed as an oracle.
Large logical lengths are tested with only one present element.
"""
import argparse
import json
from pathlib import Path
import subprocess

SCRIPT = r'''
var channel = new MessageChannel(), results=[], tests=[];
tests.push(function(){var a=new Array(4);a[1]=undefined;a[2]=7;a.self=a;return a;});
tests.push(function(){return new Array(5);});
tests.push(function(){var a=[];a.length=1000000000;a[999999999]=9;return a;});
tests.push(function(){var a=new Array(4294967295);a[4294967294]=17;a['4294967295']=23;return a;});
tests.push(function(){var a=new Array(5);Object.defineProperty(a,'1',{enumerable:true,configurable:true,get:function(){a.length=2;return 8;}});a[4]=2;return a;});
tests.push(function(){var a=new Array(4);Object.defineProperty(a,'1',{enumerable:true,configurable:true,get:function(){delete a[2];return 8;}});a[2]=9;return a;});
tests.push(function(){var a=[];Object.defineProperty(a,'0',{enumerable:true,get:function(){Object.defineProperty(a,'later',{enumerable:false});Object.defineProperty(a,'hidden',{enumerable:true});return 7;}});Object.defineProperty(a,'later',{value:9,enumerable:true,configurable:true});Object.defineProperty(a,'hidden',{value:11,enumerable:false,configurable:true});return a;});
tests.push(function(){var a=new Array(3),p=[];p[0]=44;Object.setPrototypeOf(a,p);return a;});
tests.push(function(){var x={v:1},a=new Array(3);a[1]=x;a.extra=x;return a;});
var step=0;
channel.port1.onmessage=function(e){
 var a=e.data, desc=Object.getOwnPropertyDescriptor(a,'1');
 results.push([a.length,Object.keys(a).join(','),Object.prototype.hasOwnProperty.call(a,'0'),
  Object.prototype.hasOwnProperty.call(a,'1'),Object.prototype.hasOwnProperty.call(a,'2'),
  a[1]===undefined,a[2]===undefined?null:a[2],a[999999999]===undefined?null:a[999999999],
  a.self===a,desc?desc.enumerable:null,a.extra!==undefined&&a.extra===a[1],
  a[4294967294]===undefined?null:a[4294967294],a['4294967295']===undefined?null:a['4294967295'],
  a.later===undefined?null:a.later,Object.prototype.hasOwnProperty.call(a,'hidden')]);
 step++; if(step<tests.length) channel.port2.postMessage(tests[step]());
 else {console.log(JSON.stringify(results));channel.port1.close();channel.port2.close();}
};
channel.port2.postMessage(tests[0]());
'''


def run(cmd):
    p = subprocess.run(cmd, text=True, capture_output=True, check=True, timeout=60)
    return json.loads(p.stdout.strip().splitlines()[-1])


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--binary', default='build/litebird')
    args = p.parse_args()
    expected = run(['node', '-e', SCRIPT])
    actual = run([str(Path(args.binary).resolve()), '--run-js', SCRIPT])
    if len(expected) != len(actual):
        raise SystemExit('different result counts')
    bad = 0
    for i, (e, a) in enumerate(zip(expected, actual)):
        if e != a:
            bad += 1
            print(f'case {i}: expected {e!r}, got {a!r}')
    print(f'{len(actual)-bad}/{len(actual)} MessageChannel sparse-array cases agree with Node')
    return bool(bad)


if __name__ == '__main__':
    raise SystemExit(main())
