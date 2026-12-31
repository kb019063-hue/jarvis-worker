#!/usr/bin/env python3
"""Interleave main, a byte-identical main copy and candidate; run alone."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import statistics
import subprocess

root = Path(__file__).resolve().parents[2]
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--main', type=Path, required=True)
parser.add_argument('--candidate', type=Path, required=True)
parser.add_argument('--repeats', type=int, default=11)
args = parser.parse_args()
if not 1 <= args.repeats <= 100:
    parser.error('--repeats must be 1 to 100')
if hasattr(os, 'sched_getaffinity'):
    os.sched_setaffinity(0, {min(os.sched_getaffinity(0))})
copy = root / 'build/1602-main-copy'
copy.parent.mkdir(exist_ok=True)
shutil.copy2(args.main.resolve(), copy)
binaries = {'main': args.main.resolve(), 'copy': copy, 'candidate': args.candidate.resolve()}
hashes = {k: hashlib.sha256(v.read_bytes()).hexdigest() for k, v in binaries.items()}
assert hashes['main'] == hashes['copy']
print(json.dumps({'sha256': hashes}), flush=True)
measurements = {k: [] for k in binaries}
expected = {'primitive': 160000, 'conversion': 80000}
for i in range(args.repeats + 1):
    order = list(binaries)
    order = order[i % len(order):] + order[:i % len(order)]
    for label in order:
        proc = subprocess.Popen(['timeout', '90', str(binaries[label]), '--run-script',
                                 str(root / 'tests/canvas/1602-canvas-smoothing-cost.js'),
                                 str(root / 'tests/canvas/1019-cost.html')],
                                stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True, cwd=root)
        _, status, usage = os.wait4(proc.pid, 0)
        proc.returncode = os.waitstatus_to_exitcode(status)
        out, err = proc.communicate()
        assert proc.returncode == 0 and not err.strip(), (out, err)
        rows = {}
        for line in out.splitlines():
            match = re.fullmatch(r'(primitive|conversion) checksum=(\d+) ms=([0-9.]+)', line)
            assert match, line
            name, count, elapsed = match.groups()
            assert int(count) == expected[name] and name not in rows, line
            rows[name] = float(elapsed)
        assert set(rows) == set(expected), out
        result = {'iteration': i, 'binary': label, 'ms': rows, 'rss_KiB': usage.ru_maxrss, 'warmup': i == 0}
        print(json.dumps(result), flush=True)
        if i:
            measurements[label].append(result)
medians = {k: {'ms': {mode: statistics.median(r['ms'][mode] for r in v) for mode in expected},
               'rss_KiB': statistics.median(r['rss_KiB'] for r in v)} for k, v in measurements.items()}
percent = {mode: {k: 100 * (medians[k]['ms'][mode] / medians['main']['ms'][mode] - 1) for k in ('copy', 'candidate')}
           for mode in expected}
print(json.dumps({'medians': medians, 'percent_vs_main': percent}), flush=True)
