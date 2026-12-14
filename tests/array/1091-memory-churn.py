#!/usr/bin/env python3
"""Measure the array-churn reproduction with a bounded iteration count.

The reported peak is the operating system's per-child maximum RSS, not a JS
heap statistic. Run each mode in a fresh process; `gc()` itself collects, so
only the count between its two endpoint calls is called automatic below.
"""
import argparse
import json
import os
import subprocess
import tempfile
import time
from pathlib import Path

p = argparse.ArgumentParser(description=__doc__)
p.add_argument('--binary', default='build/litebird')
p.add_argument('--iterations', type=int, default=30)
p.add_argument('--manual', action='store_true', help='also collect after each iteration')
a = p.parse_args()
if a.iterations < 1:
    p.error('--iterations must be positive')
script = '''
var before = gc().collections_count;
for (var i = 0; i < ITERATIONS; i++) {
  var a = [1, 2, 3];
  a[12440] = 'v'; a[100000] = 'f'; a.length = 100001;
  var r = a.toReversed();
  if (MANUAL) gc();
}
console.log('collections between endpoints:', gc().collections_count - before - 1);
console.log('result:', r[0], r.length);
'''.replace('ITERATIONS', str(a.iterations)).replace('MANUAL', 'true' if a.manual else 'false')
with tempfile.TemporaryDirectory(prefix='1091-gc-') as d:
    html = Path(d, 'page.html')
    html.write_text('<!doctype html><title>GC churn</title>\n')
    started = time.monotonic()
    with tempfile.TemporaryFile(mode='w+t') as stdout, tempfile.TemporaryFile(mode='w+t') as stderr:
        proc = subprocess.Popen([a.binary, '--run-js', script, str(html)], stdout=stdout, stderr=stderr)
        _, status, usage = os.wait4(proc.pid, 0)
        proc.returncode = os.waitstatus_to_exitcode(status)
        stdout.seek(0); stderr.seek(0)
        result = {'binary': a.binary, 'iterations': a.iterations, 'manual': a.manual,
                  'exit': proc.returncode, 'seconds': round(time.monotonic() - started, 3),
                  'peak_kib_linux': usage.ru_maxrss,
                  'stdout': stdout.read().strip(), 'stderr': stderr.read().strip()}
        print(json.dumps(result, indent=2))
        raise SystemExit(proc.returncode)
