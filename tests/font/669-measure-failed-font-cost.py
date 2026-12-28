#!/usr/bin/env python3
"""Run alone: failed webfont layout/render cost, base/copy/current.

One warmup plus 11 rotating repetitions; native monotonic clock and wait4
peak RSS. Every workload must retain exactly the same rendered RGBA pixels.
This measures startup + loading + layout + rasterization + PNG output, not a
standalone font-cache microbenchmark. No actual network server is involved.
"""
import argparse
import base64
import importlib.util
from pathlib import Path
import shutil
import statistics
import subprocess

ROOT = Path(__file__).resolve().parents[2]


def load(name, path):
    spec = importlib.util.spec_from_file_location(name, path)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


cost = load('font669cost', Path(__file__).with_name('652-measure-font-cost.py'))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--before', required=True)
    parser.add_argument('--after', default='build/litebird')
    parser.add_argument('--reps', type=int, default=11)
    args = parser.parse_args()
    if args.reps < 1:
        parser.error('--reps must be positive')
    directory = ROOT / 'build/669-cost'
    directory.mkdir(parents=True, exist_ok=True)
    helper = directory / 'measure-process'
    subprocess.run(['cc', '-O2', '-Wall', '-Wextra', str(ROOT/'tests/font/652-measure-process.c'), '-o', str(helper)], check=True)
    before = Path(args.before).resolve()
    control = directory / 'base-copy'
    shutil.copy2(before, control)
    binaries = {'base': str(before), 'base-copy': str(control), 'now': str(Path(args.after).resolve())}
    encoded = base64.b64encode((ROOT/'tests/font/661-third.ttf').read_bytes()).decode()
    good = '@font-face{font-family:Good;src:url(data:font/ttf;base64,' + encoded + ')}'
    bad_url = 'url(data:font/ttf;base64,' + base64.b64encode(b'not a font' + b'\0'*1014).decode() + ')'
    bad = '@font-face{font-family:Broken;src:' + ','.join([bad_url]*3) + '}'
    pages = {
        'success-control': (good, 'Good'),
        'unused-failure': (good + bad, 'Good'),
        'failed-fallback': (good + bad, 'Broken,Good'),
        'source-fallback': ('@font-face{font-family:Good;src:' + bad_url + ',url(data:font/ttf;base64,' + encoded + ')}', 'Good'),
    }
    print(f'reps={args.reps}; warmup=1; rotating base/copy/current; native child wall ms / peak RSS KiB', flush=True)
    for label, (definitions, families) in pages.items():
        html = directory / (label + '.html')
        html.write_text('<!doctype html><style>body{margin:0;background:white}' + definitions + 'div{font-size:20px;line-height:20px;font-family:' + families + '}</style>' + '<div>XYZXYZXYZXYZ</div>'*200)
        measures = {name: [] for name in binaries}
        images = {}
        names = list(binaries)
        for iteration in range(args.reps + 1):
            for name in names[iteration % 3:] + names[:iteration % 3]:
                png = directory / (label + '-' + name + '.png')
                measurement = cost.measure_process(helper, [binaries[name], '--render-png', str(png), str(html)], directory/'process.log')
                if iteration:
                    measures[name].append(measurement)
                images[name] = cost.render.read_png(png).pixels
        if len(set(images.values())) != 1:
            raise AssertionError('unchanged pixels differ: ' + label)
        for name, values in measures.items():
            print(f'{label:16} {name:9} ms={statistics.median(x[0] for x in values):.3f} rss_KiB={statistics.median(x[1] for x in values):.0f}', flush=True)
        print('pixels: unchanged exactly', flush=True)
    return 0


if __name__ == '__main__':
    raise SystemExit(main())
