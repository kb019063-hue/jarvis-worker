#!/usr/bin/env python3
"""Compare RegExp String Iterator close observations with Node.

Requires Node 22+ for iterator helpers. Uses only local processes; ECMA-262
is the authority on whether the prototype has a built-in return.
"""
import argparse
import json
from pathlib import Path
import subprocess

SCRIPT = r'''
var out=[];
function make(){return 'aaa'.matchAll(/a/g)}
var i=make(), p=Object.getPrototypeOf(i);out.push(['shape',typeof i.return,Object.prototype.hasOwnProperty.call(p,'return'),Object.getPrototypeOf(p)===Iterator.prototype]);
var i=make(), a=[];for(var m of i){a.push(m.index);break}a.push(i.next().value.index);out.push(['break',a.join(',')]);
var i=make(),a=[];i.return=function(){a.push(this===i?'called':'bad');return {done:true}};for(var m of i){a.push(m.index);break}a.push(i.next().value.index);out.push(['own',a.join(',')]);
var i=make();i.return=1;try{for(var m of i)break;out.push(['noncall','none'])}catch(e){out.push(['noncall',e.name])}
var i=make();i.return=function(){return 3};try{for(var m of i)break;out.push(['primitive','none'])}catch(e){out.push(['primitive',e.name])}
var i=make();i.return=function(){throw new Error('return')};try{for(var m of i)throw new RangeError('body')}catch(e){out.push(['throw',e.name,e.message])}
var i=make(),n=0;i.return=function(){n++;return {}};var all=Array.from(i);out.push(['complete',all.length,n,i.next().done]);
var i=make(),n=0;i.return=function(){n++;return {}};var h=i.take(1);out.push(['helper',h.next().value.index,h.next().done,n,i.next().value.index]);
var i=make(),calls=0;Object.defineProperty(i,'return',{get:function(){calls++;return null}});for(var m of i)break;out.push(['null-getter',calls,i.next().value.index]);
var i=make(),p=Object.getPrototypeOf(i),calls=0;p.return=function(){calls++;return {}};try{for(var m of i)break}finally{delete p.return}out.push(['inherited',calls]);
console.log(JSON.stringify(out));
'''


def run(cmd):
    result = subprocess.run(cmd, capture_output=True, text=True, check=True, timeout=30)
    return json.loads(result.stdout.strip().splitlines()[-1])


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--binary', default='build/litebird')
    args = p.parse_args()
    expected = run(['node', '-e', SCRIPT])
    actual = run([str(Path(args.binary).resolve()), '--run-js', SCRIPT])
    if len(expected) != len(actual):
        raise SystemExit('different result counts')
    bad = 0
    for e, a in zip(expected, actual):
        if e != a:
            print('DIFFER:', e, a)
            bad += 1
    print(f'{len(actual)-bad}/{len(actual)} close scenarios agree with Node')
    return bool(bad)


if __name__ == '__main__':
    raise SystemExit(main())
