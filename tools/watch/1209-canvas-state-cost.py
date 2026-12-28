#!/usr/bin/env python3
"""Isolated offscreen save/restore cost, comparing two litebird binaries.

    python3 tools/watch/1209-canvas-state-cost.py /tmp/watch/pm/litebird build/litebird

Run alone, not during builds or tests. Reports interleaved medians and verifies
that every process completes its entire workload.
"""
import os
from pathlib import Path
import statistics
import subprocess
import sys
import tempfile
import time

before, after = (str(Path(p).resolve()) for p in sys.argv[1:3])
script = '''function OUT(s) { console.log(s); }
var x=new OffscreenCanvas(8,8).getContext('2d');
x.fillStyle='#ff0000';x.strokeStyle='#0000ff';x.lineWidth=2;x.globalCompositeOperation='copy';
for(var i=0;i<40000;i++){x.save();x.restore();}
OUT('end => '+i);
'''
with tempfile.TemporaryDirectory(prefix='canvas-cost-') as d:
    html = Path(d) / 'page.html'; js = Path(d) / 'page.js'
    html.write_text('<!doctype html><title>cost</title>'); js.write_text(script)
    samples = {before: [], after: []}
    for run in range(10):
        for exe in ((before, after) if run % 2 == 0 else (after, before)):
            start = time.monotonic()
            proc = subprocess.Popen([exe, '--run-script', str(js), str(html)], stdout=subprocess.PIPE, stderr=subprocess.PIPE)
            out, err = proc.communicate(timeout=120)
            elapsed = time.monotonic() - start
            if proc.returncode != 0 or b'end => 40000' not in out:
                raise SystemExit(f'bad run {exe}: {proc.returncode} {out!r} {err!r}')
            if run: samples[exe].append(elapsed)
    b, a = (statistics.median(samples[x]) for x in (before, after))
    print(f'40000 save/restore cycles, median of 9, seconds: base {b:.6f}, candidate {a:.6f}, change {(a/b-1)*100:.1f}%')
