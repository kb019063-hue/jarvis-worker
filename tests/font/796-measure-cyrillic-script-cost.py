#!/usr/bin/env python3
"""Run alone: rotating base / identical-base / current Cyrillic identity cost."""
import argparse
import base64
import importlib.util
from pathlib import Path
import shutil
import statistics
import subprocess

ROOT=Path(__file__).resolve().parents[2]
spec=importlib.util.spec_from_file_location('font796cost',Path(__file__).with_name('652-measure-font-cost.py'))
cost=importlib.util.module_from_spec(spec);spec.loader.exec_module(cost)


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--before',required=True)
    parser.add_argument('--after',default='build/796-cli')
    parser.add_argument('--reps',type=int,default=11)
    args=parser.parse_args()
    if args.reps<1: parser.error('--reps must be positive')
    directory=ROOT/'build/796-cost';directory.mkdir(parents=True,exist_ok=True)
    helper=directory/'measure-process'
    subprocess.run(['cc','-O2','-Wall','-Wextra',str(ROOT/'tests/font/652-measure-process.c'),'-o',str(helper)],check=True)
    before=Path(args.before).resolve();control=directory/'base-copy';shutil.copy2(before,control)
    binaries={'base':str(before),'base-copy':str(control),'now':str(Path(args.after).resolve())}
    face=''
    for name in ['base','whole','features']:
        encoded=base64.b64encode((ROOT/f'tests/font/796-{name}.ttf').read_bytes()).decode()
        face+='@font-face{font-family:'+name+';src:url(data:font/ttf;base64,'+encoded+')}'
    print(f'reps={args.reps}; one warmup; rotating base/copy/current; native child median wall ms / RSS KiB',flush=True)
    for label,css,text,changed in [
        ('system','font-family:sans-serif','Font layout control 0123456789',False),
        ('ordinary','font-family:base,whole','XXXXXXXXXXXX',False),
        ('greek-control','font-family:features','\u03b1\u0301X\u03b1\u0301X',False),
        ('inherited','font-family:features','A\u0301XA\u0301X',False),
        ('cyrillic-inherited','font-family:features','\u0410\u0301X\u0410\u0301X',False),
        ('inherited-half','font-family:features','A\ufe2dXA\ufe2dX',False),
        # Corrected script boundaries change matching/substitution/paint.
        ('script-edge','font-family:base,whole','A\ufe2eXA\ufe2fX',True),
        ('named-mark','font-family:base,whole','\u0410\U0001e08fX\u0410\U0001e08fX',True),
        ('out-of-block','font-family:features','\u0410\u1c80X\u0410\U0001e030X',True),
        ('installed','font-family:base','\u0410\U0001e08fX\u0410\U0001e08fX',True),
    ]:
        paths=[str(ROOT/'tests/font/796-whole.ttf')] if label=='installed' else []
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
