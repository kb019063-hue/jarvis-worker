#!/usr/bin/env python3
"""Compare a batch of stylesheet writes, then one geometry read, on two builds.

Usage: python3 tools/watch/1143-cssom-batch-cost.py MAIN_BINARY CANDIDATE_BINARY
Run alone. The generated page has 300 rules and writes the first 5,000 times;
the final style and offset are printed as a correctness control. RSS is the
peak for that child from wait4, not a cumulative high water mark.
"""
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import time

if len(sys.argv) != 3:
    raise SystemExit(__doc__)

with tempfile.TemporaryDirectory(prefix="cssom-batch-") as tmp:
    root = Path(tmp)
    rules = "".join(f".x{i} {{ width: {i % 50 + 1}px; color: rgb(1,2,3) }}\n" for i in range(300))
    (root / "page.html").write_text('<!doctype html><style id="sheet">' + rules + '</style><div class="x0"></div>')
    (root / "probe.js").write_text('''function OUT(s) { console.log(s); }
var s=document.getElementById('sheet').sheet;
for(var i=0;i<5000;i++) s.cssRules[0].style.width=(i%2?'22px':'21px');
OUT('last => '+s.cssRules[0].style.width);
OUT('offset => '+document.querySelector('.x0').offsetWidth);
''')
    for binary in sys.argv[1:]:
        for repeat in range(3):
            with tempfile.TemporaryFile() as out, tempfile.TemporaryFile() as err:
                start = time.monotonic()
                child = subprocess.Popen([binary, '--run-script', str(root / 'probe.js'), str(root / 'page.html')],
                                         stdout=out, stderr=err)
                _, status, usage = os.wait4(child.pid, 0)
                elapsed = time.monotonic() - start
                child.returncode = os.waitstatus_to_exitcode(status)
                out.seek(0)
                err.seek(0)
                output = out.read().decode().strip().replace('\n', '; ')
                error = err.read().decode().strip()
                print(f'{binary} run {repeat + 1}: {elapsed:.3f}s, {usage.ru_maxrss} KiB, '
                      f'exit {child.returncode}, {output}')
                if child.returncode:
                    raise SystemExit(error or f'{binary}: failed')
