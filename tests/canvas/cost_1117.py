#!/usr/bin/env python3
"""Run alone: main, identical main-copy control, candidate, interleaved.
python3 tests/canvas/cost_1117.py --main build/1117-main --candidate build/litebird
Wall times include process startup and GC. Allocating loops use tiny bitmaps,
short batches and gc() between batches. Print raw measurements and medians.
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
p.add_argument('--repeats', type=int, default=9)
a = p.parse_args()
os.sched_setaffinity(0, {min(os.sched_getaffinity(0))})
before, after = a.main.resolve(), a.candidate.resolve()
copy = ROOT / 'build/1117-main-copy'
shutil.copy2(before, copy)
assert hashlib.sha256(before.read_bytes()).digest() == hashlib.sha256(copy.read_bytes()).digest()
binaries = {'main':before, 'copy':copy, 'candidate':after}
print(json.dumps({'sha256':{k:hashlib.sha256(v.read_bytes()).hexdigest() for k,v in binaries.items()}}), flush=True)
for script in ['1117-gradient-cost.js', '1117-gradient-lookup-cost.js']:
    measurements = {key:[] for key in binaries}
    checksums = set()
    for iteration in range(a.repeats+1):
        order = list(binaries)
        order = order[iteration%3:]+order[:iteration%3]
        for label in order:
            start=time.perf_counter()
            proc=subprocess.Popen(['timeout','90',str(binaries[label]),'--run-script',str(ROOT/'tests/canvas'/script),str(ROOT/'tests/canvas/1117-gradient-factories.html')],
                                  stdout=subprocess.PIPE,stderr=subprocess.PIPE,text=True,cwd=ROOT)
            _, status, usage = os.wait4(proc.pid, 0)
            proc.returncode = os.waitstatus_to_exitcode(status)
            elapsed=time.perf_counter()-start
            output, error = proc.communicate()
            assert proc.returncode == 0, (proc.returncode, error)
            expected = 'factory checksum=12000' if script == '1117-gradient-cost.js' else 'lookup checksum=240000'
            assert output.strip() == expected, (script, output, error)
            assert not error.strip(), error
            checksums.add(output.strip())
            rss=usage.ru_maxrss
            print(json.dumps({'script':script,'iteration':iteration,'binary':label,'seconds':elapsed,'rss_KiB':rss,'output':output.strip(),'warmup':iteration==0}),flush=True)
            if iteration: measurements[label].append((elapsed,rss))
    assert len(checksums)==1
    medians={label:{'seconds':statistics.median(x[0] for x in values),'rss_KiB':statistics.median(x[1] for x in values)} for label,values in measurements.items()}
    print(json.dumps({'script':script,'medians':medians,'copy_vs_main_percent':100*(medians['copy']['seconds']/medians['main']['seconds']-1),'candidate_vs_main_percent':100*(medians['candidate']['seconds']/medians['main']['seconds']-1)}),flush=True)
