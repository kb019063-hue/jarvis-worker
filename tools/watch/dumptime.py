#!/usr/bin/env python3
"""The time of a page's layout, or of its picture, by main's build and by a
pull request's.

  tools/watch/dumptime.py N [--rss] [--png] PAGE.html ...

N was built by tools/watch/alone.sh. Each page is given to both builds
three times, turn about, on core 0: `--dump-layout` (or `--render-png`
with --png). One line for each page: the milliseconds of main's runs,
of the head's, whether the two outputs are the same bytes, and with
--rss the most memory a run of each took, in MB. Run it under
tools/watch/quiet.sh while a queue builds."""
import os, subprocess, sys, tempfile, time

state = os.environ.get('WATCH_STATE', '/tmp/watch')
args = sys.argv[1:]
if not args:
    sys.exit(__doc__)
n = args.pop(0)
rss = '--rss' in args
png = '--png' in args
pages = [a for a in args if not a.startswith('--')]
head8, main8 = open(f'{state}/keep/a{n}.at').read().split()[:2]
M, H = f'{state}/st{main8}/pm/litebird', f'{state}/keep/a{n}.litebird'
tmp = tempfile.mkdtemp(prefix='dumptime.')


def run(b, p, tag):
    out = os.path.join(tmp, tag + ('.png' if png else '.txt'))
    cmd = ['taskset', '-c', '0', b] + (['--render-png', out, p] if png else ['--dump-layout', p])
    t = time.time()
    with open(os.devnull if png else out, 'wb') as f:
        pr = subprocess.Popen(cmd, stdout=f, stderr=subprocess.DEVNULL)
        _, status, ru = os.wait4(pr.pid, 0)
        pr.returncode = status
    ms = int((time.time() - t) * 1000)
    data = open(out, 'rb').read() if os.path.exists(out) else b''
    return ms, data, ru.ru_maxrss // 1024, status


print('%-22s %-20s %-20s %s' % ('', 'main ' + main8, 'with #%s %s' % (n, head8), 'the output'))
for p in pages:
    tm, th, mem = [], [], [0, 0]
    dm = dh = b''
    bad = ''
    for _ in range(3):
        ms, dm, r, st = run(M, p, 'm'); tm.append(ms); mem[0] = max(mem[0], r)
        if st: bad = ' (main ended with status %d)' % st
        ms, dh, r, st = run(H, p, 'h'); th.append(ms); mem[1] = max(mem[1], r)
        if st: bad += ' (the head ended with status %d)' % st
    same = 'the same' if dm == dh else 'DIFFER (%d and %d bytes)' % (len(dm), len(dh))
    extra = '  rss MB: main %d, with it %d' % (mem[0], mem[1]) if rss else ''
    print('%-22s %-20s %-20s %s%s%s' % (os.path.basename(p)[:22], ' '.join(map(str, tm)), ' '.join(map(str, th)), same, extra, bad))
print('load', ' '.join(open('/proc/loadavg').read().split()[:3]), time.strftime('%H:%M:%S', time.gmtime()))
