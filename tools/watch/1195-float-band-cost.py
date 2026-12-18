#!/usr/bin/env python3
"""Run alone: python3 tools/watch/1195-float-band-cost.py MAIN CANDIDATE.

Times static documents with increasing staggered-height floats and an overwide
first word. This exercises float placement and band-edge search together.
"""
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import time

if len(sys.argv) != 3:
    raise SystemExit(__doc__)
with tempfile.TemporaryDirectory(prefix="float-band-") as tmp:
    root = Path(tmp)
    script = root / 'probe.js'
    script.write_text('function OUT(s) { console.log(s); }\nOUT("height => "+document.querySelector("main").offsetHeight);\n')
    for count in (100, 500, 1000, 2000, 4000):
        page = root / 'page.html'
        page.write_text('<!doctype html><style>body{margin:0}main{width:10000px;font:16px/20px monospace}i{float:left;width:1px}</style><main>' + ''.join(f'<i style="height:{i+1}px"></i>' for i in range(count)) + '<span>' + 'x' * 1300 + '</span></main>')
        for binary in sys.argv[1:]:
            with tempfile.TemporaryFile() as out:
                t = time.monotonic()
                child = subprocess.Popen([binary, '--run-script', str(script), str(page)], stdout=out)
                _, status, usage = os.wait4(child.pid, 0)
                elapsed = time.monotonic() - t
                code = os.waitstatus_to_exitcode(status)
                out.seek(0)
                print(f'{count:5} {binary}: {elapsed:.3f}s {usage.ru_maxrss} KiB status {code} {out.read().decode().strip()}', flush=True)
                if code:
                    raise SystemExit(code)
