#!/usr/bin/env python3
"""The time of a script's rows by main's build and by a pull request's.

  tools/watch/timeit.py N DIR SCRIPT.js PAGE.html [RUNS [SECONDS]]

N was built by tools/watch/alone.sh ($WATCH_STATE/keep/aN.at names the
main it stands on). The script, in DIR, prints one line for each row,

  t LABEL => ANSWER in K ms

and each build runs it RUNS times (3), turn about, on core 0. One line
for each row: the K of main's runs, the K of the head's, and whether the
ANSWERs are the same. Run it under tools/watch/quiet.sh while a queue
builds. A row is kept light: a page that takes minutes is not asked in
a watch."""
import os, re, subprocess, sys

state = os.environ.get('WATCH_STATE', '/tmp/watch')
if len(sys.argv) < 5:
    sys.exit(__doc__)
n, d, script, page = sys.argv[1:5]
runs = int(sys.argv[5]) if len(sys.argv) > 5 else 3
secs = int(sys.argv[6]) if len(sys.argv) > 6 else 120
head8, main8 = open(f'{state}/keep/a{n}.at').read().split()[:2]
bins = [(f'main {main8}', f'{state}/st{main8}/pm/litebird'), (f'with #{n} {head8}', f'{state}/keep/a{n}.litebird')]
row = re.compile(r'^t (.*) => (.*) in (\d+) ms$')
got = [{}, {}]
order = []
for _ in range(runs):
    for i, (_, b) in enumerate(bins):
        try:
            out = subprocess.run(['taskset', '-c', '0', b, '--run-script', script, page], cwd=d, capture_output=True, text=True, timeout=secs).stdout
        except subprocess.TimeoutExpired as e:
            out = (e.stdout or b'').decode('utf-8', 'replace') if isinstance(e.stdout, bytes) else (e.stdout or '')
            out += '\nt (the run did not finish in %d s) => none in 0 ms' % secs
        for line in out.splitlines():
            m = row.match(line)
            if not m:
                continue
            label, answer, ms = m.group(1), m.group(2), int(m.group(3))
            if label not in order:
                order.append(label)
            got[i].setdefault(label, []).append((ms, answer))
print('%-58s %-22s %-22s %s' % ('', bins[0][0], bins[1][0], 'answers'))
for label in order:
    a, b = got[0].get(label, []), got[1].get(label, [])
    sa, sb = sorted({x[1] for x in a}), sorted({x[1] for x in b})
    same = 'the same' if sa == sb and len(sa) == 1 else 'DIFFER: main %s | head %s' % ([s[:40] for s in sa], [s[:40] for s in sb])
    print('%-58s %-22s %-22s %s' % (label[:58], ' '.join(str(x[0]) for x in a) or 'no line', ' '.join(str(x[0]) for x in b) or 'no line', same))
print('load', open('/proc/loadavg').read().split()[:3], subprocess.run(['date', '-u', '+%H:%M:%S'], capture_output=True, text=True).stdout.strip())
