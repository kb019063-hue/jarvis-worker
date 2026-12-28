#!/usr/bin/env python3
"""Run alone: rotating main / identical-main / candidate Indic normalization cost."""
import argparse
import base64
import importlib.util
from pathlib import Path
import shutil
import statistics
import subprocess

ROOT=Path(__file__).resolve().parents[2]
spec=importlib.util.spec_from_file_location('font955cost',Path(__file__).with_name('652-measure-font-cost.py'))
cost=importlib.util.module_from_spec(spec);spec.loader.exec_module(cost)


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--before',required=True)
    parser.add_argument('--after',default='build/955-cli')
    parser.add_argument('--reps',type=int,default=11)
    args=parser.parse_args()
    if args.reps<1: parser.error('--reps must be positive')
    directory=ROOT/'build/955-cost';directory.mkdir(parents=True,exist_ok=True)
    helper=directory/'measure-process'
    subprocess.run(['cc','-O2','-Wall','-Wextra',str(ROOT/'tests/font/652-measure-process.c'),'-o',str(helper)],check=True)
    before=Path(args.before).resolve();control=directory/'base-copy';shutil.copy2(before,control)
    binaries={'base':str(before),'base-copy':str(control),'now':str(Path(args.after).resolve())}
    face=''
    for name in ['full','no-nukta','nominal','no-ignorable','no-space']:
        encoded=base64.b64encode((ROOT/f'tests/font/955-{name}.ttf').read_bytes()).decode()
        face+='@font-face{font-family:'+name+';src:url(data:font/ttf;base64,'+encoded+')}'
    for name,label,coverage in [('fragmentbase','full','U+0931'),('fragmentmark','no-space','U+0300-036F')]:
        encoded=base64.b64encode((ROOT/f'tests/font/955-{label}.ttf').read_bytes()).decode()
        face+='@font-face{font-family:'+name+';src:url(data:font/ttf;base64,'+encoded+');unicode-range:'+coverage+'}'
    print(f'reps={args.reps}; one warmup; rotating base/copy/current; native child median wall ms / RSS KiB',flush=True)
    for label,css,text,changed in [
        ('system','font-family:sans-serif','Font layout control 0123456789',False),
        ('ordinary','font-family:full','XXXXXXXXXXXX',False),
        ('greek-control','font-family:full','\u03b1\u0301X\u03b1\u0301X',False),
        ('covered','font-family:full','\u0929X\u0934X',True),
        ('excluded','font-family:full','\u0958X\u0959X',True),
        ('expanded','font-family:full','\u0928\u093cX\u0933\u093cX',True),
        ('mark-bearing','font-family:full','\u0929\u0301X\u0934\u0301X',False),
        ('missing-nukta','font-family:no-nukta','\u0929X\u0958X',False),
        ('nominal','font-family:nominal','\u0929X\u0958X',False),
        ('variation','font-family:full','\u0929\ufe0fX\u0958\ufe0fX',False),
        ('absent-cgj','font-family:no-ignorable','\u0929\u034fX\u0934\u034fX',False),
        ('absent-space','font-family:no-space','\u0929\u034f',False),
        ('mark-fragment','font-family:fragmentbase,fragmentmark','\u0931\u0301\u034f',False),
        ('rra-exempt','font-family:full','\u0931X\u0931\u0301X',False),
        ('reorder','font-family:full','\u0958\u0315\u0323X',True),
    ]:
        paths=[]
        html=directory/(label+'.html')
        html.write_text('<!doctype html><meta charset=utf-8><style>body{margin:0;background:white}'+('' if label=='system' else face)+
                        'div{font-size:20px;line-height:20px;'+css+'}</style>'+('<div>'+text+'</div>')*200)
        values={name:[] for name in binaries};images={};names=list(binaries)
        for iteration in range(args.reps+1):
            for name in names[iteration%3:]+names[:iteration%3]:
                png=directory/(label+'-'+name+'.png')
                measurement=cost.measure_process(helper,[binaries[name],str(len(paths)),*paths,'--render-png',str(png),str(html)],directory/'process.log')
                if iteration: values[name].append(measurement)
                images[name]=cost.render.read_png(png).pixels
        assert images['base']==images['base-copy'],'base copy pixels differ'
        assert (images['base']!=images['now'])==changed,'unexpected pixel equality/difference: '+label
        for name,measurements in values.items():
            print(f'{label:12} {name:9} ms={statistics.median(v[0] for v in measurements):.3f} rss_KiB={statistics.median(v[1] for v in measurements):.0f}',flush=True)
        print('pixels: '+('intentionally changed; not identical work' if changed else 'unchanged exactly'),flush=True)
    return 0


if __name__=='__main__':
    raise SystemExit(main())
