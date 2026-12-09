#!/usr/bin/env python3
"""Run alone: main, identical main-copy control, candidate, interleaved.
python3 tests/canvas/cost_1001.py --main build/1001-main --candidate build/litebird
Wall times include process startup and GC. Allocating loops use tiny bitmaps,
short batches and gc() between batches. Print raw measurements and medians.
"""
import argparse
import hashlib
import json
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
before, after = a.main.resolve(), a.candidate.resolve()
copy = ROOT / 'build/1001-main-copy'
shutil.copy2(before, copy)
assert hashlib.sha256(before.read_bytes()).digest() == hashlib.sha256(copy.read_bytes()).digest()
binaries = {'main':before, 'copy':copy, 'candidate':after}
print(json.dumps({'sha256':{k:hashlib.sha256(v.read_bytes()).hexdigest() for k,v in binaries.items()}}), flush=True)
for script in ['1001-cost.js', '1001-cost-create.js']:
    measurements = {key:[] for key in binaries}
    checksums = set()
    for iteration in range(a.repeats+1):
        order = list(binaries)
        order = order[iteration%3:]+order[:iteration%3]
        for label in order:
            start=time.perf_counter()
            proc=subprocess.run(['/usr/bin/time','-f','RSS_KiB=%M',str(binaries[label]),'--run-script',str(ROOT/'tests/canvas'/script),str(ROOT/'tests/canvas/1001-cost.html')],
                                capture_output=True,text=True,check=True,timeout=90,cwd=ROOT)
            elapsed=time.perf_counter()-start
            checksums.add(proc.stdout.strip())
            rss=int(proc.stderr.rsplit('RSS_KiB=',1)[1].splitlines()[0])
            print(json.dumps({'script':script,'iteration':iteration,'binary':label,'seconds':elapsed,'rss_KiB':rss,'output':proc.stdout.strip(),'warmup':iteration==0}),flush=True)
            if iteration: measurements[label].append((elapsed,rss))
    assert len(checksums)==1
    medians={label:{'seconds':statistics.median(x[0] for x in values),'rss_KiB':statistics.median(x[1] for x in values)} for label,values in measurements.items()}
    print(json.dumps({'script':script,'medians':medians,'copy_vs_main_percent':100*(medians['copy']['seconds']/medians['main']['seconds']-1),'candidate_vs_main_percent':100*(medians['candidate']['seconds']/medians['main']['seconds']-1)}),flush=True)
