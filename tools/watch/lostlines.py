"""What tools/watch/try.sh left of a page, for a note's own counts: load(FILE) gives {question: answer} of the lines
`question => answer`; three(BASE) the browser's, main's and the pull request's (BASE.chrome, BASE.main, BASE.lot);
counts(c, m, w) the numbers of the count line; lost(c, m, w) and mended(c, m, w) the questions. A page with a
NAME.standard: filter by the same expressions first, or the numbers are not try.sh's."""
def load(path):
    d = {}
    for line in open(path, errors='replace').read().split('\n'):
        if ' => ' in line:
            q, a = line.split(' => ', 1); d[q] = a
    return d
def three(base): return tuple(load(base + '.' + x) for x in ('chrome', 'main', 'lot'))
def lost(c, m, w): return [q for q in c if m.get(q) == c[q] != w.get(q)]
def mended(c, m, w): return [q for q in c if m.get(q) != c[q] == w.get(q)]
def counts(c, m, w):
    return {'n': len(c), 'main': sum(1 for q in c if m.get(q) != c[q]), 'with_': sum(1 for q in c if w.get(q) != c[q]), 'mended': len(mended(c, m, w)), 'lost': len(lost(c, m, w))}
