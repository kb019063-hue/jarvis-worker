#!/usr/bin/env python3
"""Run alone: main, identical main-copy control, candidate, interleaved.
python3 tests/dom/cost_1182.py --main build/1182-main --candidate build/litebird
Wall times include process startup and GC. The scripts answer one pure count
each, so the three runs are comparable. Print raw measurements and medians.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import shutil
import statistics
import subprocess
import time

ROOT = Path(__file__).resolve().parents[2]
p = argparse.ArgumentParser(description=__doc__)
p.add_argument('--main', type=Path, required=True)
p.add_argument('--candidate', type=Path, required=True)
p.add_argument('--repeats', type=int, default=17)
a = p.parse_args()
os.sched_setaffinity(0, {min(os.sched_getaffinity(0))})
before, after = a.main.resolve(), a.candidate.resolve()
copy = ROOT / 'build/1182-main-copy'
shutil.copy2(before, copy)
assert hashlib.sha256(before.read_bytes()).digest() == hashlib.sha256(copy.read_bytes()).digest()
binaries = {'main': before, 'copy': copy, 'candidate': after}
print(json.dumps({'sha256': {k: hashlib.sha256(v.read_bytes()).hexdigest() for k, v in binaries.items()}}), flush=True)
for script in ['1182-detach-cost.js', '1182-realm-cost.js']:
    measurements = {key: [] for key in binaries}
    checksums = set()
    for iteration in range(a.repeats + 1):
        order = list(binaries)
        order = order[iteration % 3:] + order[:iteration % 3]
        for label in order:
            start = time.perf_counter()
            proc = subprocess.Popen(['timeout', '90', str(binaries[label]), '--run-script', str(ROOT / 'tests/dom' / script), str(ROOT / 'tests/dom/1182-cost.html')],
                                    stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True, cwd=ROOT)
            _, status, usage = os.wait4(proc.pid, 0)
            proc.returncode = os.waitstatus_to_exitcode(status)
            elapsed = time.perf_counter() - start
            output, error = proc.communicate()
            assert proc.returncode == 0, (proc.returncode, error)
            expected = 'detach checksum=300' if script == '1182-detach-cost.js' else 'realm checksum=600'
            assert output.strip() == expected, (script, output, error)
            assert not error.strip(), error
            checksums.add(output.strip())
            rss = usage.ru_maxrss
            print(json.dumps({'script': script, 'iteration': iteration, 'binary': label, 'seconds': elapsed, 'rss_KiB': rss, 'output': output.strip(), 'warmup': iteration == 0}), flush=True)
            if iteration:
                measurements[label].append((elapsed, rss))
    assert len(checksums) == 1
    medians = {label: {'seconds': statistics.median(x[0] for x in values), 'rss_KiB': statistics.median(x[1] for x in values)} for label, values in measurements.items()}
    print(json.dumps({'script': script, 'medians': medians, 'copy_vs_main_percent': 100 * (medians['copy']['seconds'] / medians['main']['seconds'] - 1), 'candidate_vs_main_percent': 100 * (medians['candidate']['seconds'] / medians['main']['seconds'] - 1)}), flush=True)
