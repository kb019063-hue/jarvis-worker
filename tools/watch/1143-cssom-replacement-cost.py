#!/usr/bin/env python3
"""Measure retained CSSStyleSheet objects after repeated source replacement.

Usage: python3 tools/watch/1143-cssom-replacement-cost.py MAIN CANDIDATE [COUNT]
Run alone. Each child replaces a style's text COUNT times (default 50,000) and reads its sheet;
the script retains only the last sheet. Peak RSS comes from wait4 for that child.
"""
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import time

if len(sys.argv) not in (3, 4):
    raise SystemExit(__doc__)
count = int(sys.argv[3]) if len(sys.argv) == 4 else 50000
if count <= 0:
    raise SystemExit("COUNT must be positive")

with tempfile.TemporaryDirectory(prefix="cssom-replace-") as tmp:
    root = Path(tmp)
    (root / "page.html").write_text('<!doctype html><style id="s">.a{width:10px}</style><div class="a"></div>')
    (root / "probe.js").write_text('''function OUT(s) { console.log(s); }
var el=document.getElementById('s');
for(var i=0;i<COUNT;i++){el.textContent='.a{width:'+(10+i%2)+'px}';var sheet=el.sheet;}
OUT('end => '+sheet.cssRules.length);
'''.replace("COUNT", str(count)))
    for binary in sys.argv[1:3]:
        with tempfile.TemporaryFile() as out, tempfile.TemporaryFile() as err:
            start = time.monotonic()
            child = subprocess.Popen([binary, '--run-script', str(root / 'probe.js'), str(root / 'page.html')],
                                     stdout=out, stderr=err)
            _, status, usage = os.wait4(child.pid, 0)
            elapsed = time.monotonic() - start
            child.returncode = os.waitstatus_to_exitcode(status)
            out.seek(0)
            err.seek(0)
            print(f'{binary}: {elapsed:.3f}s, {usage.ru_maxrss} KiB, exit {child.returncode}, '
                  f'{out.read().decode().strip()}')
            if child.returncode:
                raise SystemExit(err.read().decode() or f'{binary}: failed')
