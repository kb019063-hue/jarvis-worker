#!/usr/bin/env python3
"""Run alone: interleave main, byte-identical main copy and candidate."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import shutil
import statistics
import subprocess
import time

root = Path(__file__).resolve().parents[2]
p = argparse.ArgumentParser(description=__doc__)
p.add_argument('--main', type=Path, required=True)
p.add_argument('--candidate', type=Path, required=True)
p.add_argument('--repeats', type=int, default=11)
a = p.parse_args()
os.sched_setaffinity(0, {min(os.sched_getaffinity(0))})
copy = root / 'build/1665-main-copy'
shutil.copy2(a.main.resolve(), copy)
bins = {'main': a.main.resolve(), 'copy': copy, 'candidate': a.candidate.resolve()}
hashes = {k: hashlib.sha256(v.read_bytes()).hexdigest() for k, v in bins.items()}
assert hashes['main'] == hashes['copy']
print(json.dumps({'sha256': hashes}), flush=True)
measurements = {k: [] for k in bins}
for i in range(a.repeats + 1):
    order = list(bins)
    order = order[i % 3:] + order[:i % 3]
    for label in order:
        start = time.perf_counter()
        proc = subprocess.Popen(['timeout', '90', str(bins[label]), '--run-script',
                                 str(root / 'tests/canvas/1665-shadow-members-cost.js'),
                                 str(root / 'tests/canvas/1019-cost.html')],
                                stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True, cwd=root)
        _, status, usage = os.wait4(proc.pid, 0)
        proc.returncode = os.waitstatus_to_exitcode(status)
        elapsed = time.perf_counter() - start
        out, err = proc.communicate()
        expected = 'shadow-members checksum=696000' if label == 'candidate' else 'shadow-members checksum=708000'
        assert proc.returncode == 0 and out.strip() == expected and not err.strip(), (label, out, err)
        print(json.dumps({'iteration': i, 'binary': label, 'seconds': elapsed, 'rss_KiB': usage.ru_maxrss,
                          'warmup': i == 0}), flush=True)
        if i: measurements[label].append((elapsed, usage.ru_maxrss))
medians = {k: {'seconds': statistics.median(t for t, _ in v),
               'rss_KiB': statistics.median(r for _, r in v)} for k, v in measurements.items()}
print(json.dumps({'medians': medians,
                  'copy_vs_main_percent': 100 * (medians['copy']['seconds'] / medians['main']['seconds'] - 1),
                  'candidate_vs_main_percent': 100 * (medians['candidate']['seconds'] / medians['main']['seconds'] - 1)}), flush=True)
