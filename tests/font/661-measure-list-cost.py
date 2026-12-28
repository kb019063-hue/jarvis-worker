#!/usr/bin/env python3
"""Run alone: rotating before / identical-before / current font-list cost.

python3 tests/font/661-measure-list-cost.py --before build/litebird-before-661
Uses the existing native monotonic-clock/wait4 helper, not inherited Python
RSS. The unchanged workload requires exact pixels. Changed output in the
fallback workload is intentional and must not be called a speed regression
for an identical workload. Costs include startup/layout/raster/PNG output.
"""
import argparse
import importlib.util
from pathlib import Path
import shutil
import statistics
import subprocess


def load(name, path):
    spec=importlib.util.spec_from_file_location(name,path)
    module=importlib.util.module_from_spec(spec);spec.loader.exec_module(module)
    return module


ROOT=Path(__file__).resolve().parents[2]
cost=load('font661cost',Path(__file__).with_name('652-measure-font-cost.py'))
render=load('font661render',Path(__file__).with_name('661-check-list-render.py'))


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--before',required=True)
    parser.add_argument('--after',default='build/litebird')
    parser.add_argument('--reps',type=int,default=11)
    args=parser.parse_args()
    directory=ROOT/'build/661-cost';directory.mkdir(parents=True,exist_ok=True)
    helper=directory/'measure-process'
    subprocess.run(['cc','-O2','-Wall','-Wextra',str(ROOT/'tests/font/652-measure-process.c'),'-o',str(helper)],check=True)
    before=Path(args.before).resolve();control=directory/'base-copy';shutil.copy2(before,control)
    binaries={'base':str(before),'base-copy':str(control),'now':str(Path(args.after).resolve())}
    definitions=render.face('First','first')+render.face('Second','second')+render.face('Third','third')
    print(f'reps={args.reps}; one warmup; rotating base/copy/current; median native child wall ms / RSS KiB',flush=True)
    for label,families in [('first-covers','Third,First,Second'),('named-fallback','First,Second,Third')]:
        html=directory/(label+'.html')
        html.write_text('<!doctype html><style>body{margin:0}'+definitions+'div{font-size:20px;font-family:'+families+'}</style>'+'<div>XYZXYZXYZXYZ</div>'*200)
        measures={name:[] for name in binaries};images={}
        names=list(binaries)
        for iteration in range(args.reps+1):
            for name in names[iteration%3:]+names[:iteration%3]:
                png=directory/(label+'-'+name+'.png')
                measurement=cost.measure_process(helper,[binaries[name],'--render-png',str(png),str(html)],directory/'process.log')
                if iteration:measures[name].append(measurement)
                images[name]=cost.render.read_png(png).pixels
        if images['base']!=images['base-copy']:
            raise AssertionError('identical-base copy pixels differ')
        if label=='first-covers' and images['base']!=images['now']:
            raise AssertionError('unchanged control pixels differ')
        if label=='named-fallback' and images['base']==images['now']:
            raise AssertionError('expected named fallback pixel change is absent')
        for name,values in measures.items():
            print(f'{label:15} {name:9} ms={statistics.median(x[0] for x in values):.3f} rss_KiB={statistics.median(x[1] for x in values):.0f}',flush=True)
        print('pixels: '+('unchanged exactly' if label=='first-covers' else 'intentionally changed; base/copy exact'),flush=True)
    return 0


if __name__=='__main__':
    raise SystemExit(main())
