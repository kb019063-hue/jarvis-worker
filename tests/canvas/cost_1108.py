#!/usr/bin/env python3
"""Run exclusively: pinned main/main-copy/candidate factory and fill timings.
python3 tests/canvas/cost_1108.py --main build/1108-main/litebird --candidate build/litebird
One warmup and nine interleaved measured rounds by default; raw milliseconds
come from performance.now() around the bounded loops, not process startup.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import shutil
import statistics
import subprocess

ROOT = Path(__file__).resolve().parents[2]
p = argparse.ArgumentParser(description=__doc__)
p.add_argument('--main', type=Path, required=True)
p.add_argument('--candidate', type=Path, required=True)
p.add_argument('--repeats', type=int, default=9)
a = p.parse_args()
copy = ROOT / 'build/1108-main-copy'
shutil.copy2(a.main.resolve(), copy)
bins = {'main': a.main.resolve(), 'copy': copy, 'candidate': a.candidate.resolve()}
os.sched_setaffinity(0, {min(os.sched_getaffinity(0))})
print(json.dumps({'sha256': {k: hashlib.sha256(v.read_bytes()).hexdigest() for k, v in bins.items()}}), flush=True)
measurements = {}
for n in range(a.repeats + 1):
    order = list(bins)
    order = order[n % 3:] + order[:n % 3]
    for label in order:
        r = subprocess.run([str(bins[label]), '--run-script', 'tests/canvas/1108-pattern-cost.js',
                            'tests/canvas/1108-pattern-factories.html'],
                           cwd=ROOT, text=True, capture_output=True, timeout=30)
        assert r.returncode == 0 and not r.stderr, (label, r.stdout, r.stderr)
        values = dict((key, float(value)) for key, value in
                      (line.split(' => ') for line in r.stdout.splitlines()))
        assert set(values) == {'10000 pattern snapshots', '2000 pattern fills', '2000 ordinary fills'}
        print(json.dumps({'round': n, 'binary': label, 'ms': values}), flush=True)
        if n:
            for key, value in values.items():
                measurements.setdefault(key, {}).setdefault(label, []).append(value)
print(json.dumps({'medians_ms': {key: {label: statistics.median(values) for label, values in row.items()}
                                 for key, row in measurements.items()}}), flush=True)
