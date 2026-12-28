#!/usr/bin/env python3
"""asklot.py BIN N:DIR/NAME [N:DIR/NAME ...]

Each page asked of BIN, a lot built whole (tools/watch/prelot.sh), and its lines read against the browser's
($WATCH_STATE/pgs/DIR/NAME.chrome) and against what head N answered alone on main
($WATCH_STATE/res/N.NAME.lot and .main, written by tools/watch/q.sh). The answers go to
$WATCH_STATE/res/lot.N.NAME. For each page one line of counts, then the first lines that differ from the head
alone. Exit 1 when a line that a head had right alone is wrong in the lot, or a page does not finish: two heads
that each lose nothing can lose a line together.
"""
import os
import subprocess
import sys

W = os.environ.get('WATCH_STATE', '/tmp/watch')


def load(path):
    d = {}
    for line in open(path, errors='replace').read().split('\n'):
        if ' => ' in line:
            k, v = line.split(' => ', 1)
            d[k] = v
    return d


def main():
    binp, bad = sys.argv[1], 0
    for spec in sys.argv[2:]:
        n, page = spec.split(':')
        d, name = page.split('/')
        pd = '%s/pgs/%s' % (W, d)
        try:
            out = subprocess.run([binp, '--run-script', name + '.js', name + '.html'], cwd=pd,
                                 capture_output=True, text=True, timeout=180).stdout
        except subprocess.TimeoutExpired:
            print('%-14s #%s: DID NOT FINISH in 180 s' % (page, n))
            bad += 1
            continue
        kept = '%s/res/lot.%s.%s' % (W, n, name)
        open(kept, 'w').write(out)
        L, B = load(kept), load('%s/%s.chrome' % (pd, name))
        H, M = load('%s/res/%s.%s.lot' % (W, n, name)), load('%s/res/%s.%s.main' % (W, n, name))
        keys = [k for k in B if k in H]
        differ = [k for k in keys if L.get(k) != H[k]]
        worse = [k for k in differ if H[k] == B[k]]
        lost = [k for k in keys if M.get(k) == B[k] and L.get(k) != B[k]]
        print('%-14s #%s: %d lines; wrong with the lot %d (the head alone %d, main %d); differ from the head '
              'alone %d, of them right alone %d; lost against main %d'
              % (page, n, len(keys), sum(L.get(k) != B[k] for k in keys), sum(H[k] != B[k] for k in keys),
                 sum(M.get(k) != B[k] for k in keys), len(differ), len(worse), len(lost)))
        for k in differ[:6]:
            print('     ', k[:110], '| browser', B[k][:40], '| alone', H[k][:40], '| lot', str(L.get(k))[:40])
        bad += len(worse)
    sys.exit(1 if bad else 0)


if __name__ == '__main__':
    main()
