#!/usr/bin/env python3
"""Independent rational-coordinate nearest-neighbour tie proof, not a waiver.
Run the twin .js page through chrome.sh (and --run-script for the candidate),
then give both output files here. Every off-boundary sample has one legal
colour, and every exact tie has two. No tolerance or arbitrary colour is used.
Only Lander may authorize a standard exception for the separate main trial.
"""
import sys
from fractions import Fraction
from pathlib import Path

RED = '255,0,0,255'
BLUE = '0,0,255,255'


def check(path):
    data = dict(line.split(' => ', 1) for line in Path(path).read_text().splitlines() if ' => ' in line)
    assert data.pop('the end') == 'reached'
    assert len(data) == 192, len(data)
    ties = unique = 0
    for key, actual in data.items():
        offset, x, y = key.split('/')
        # Inverse of [1 1 offset; 0 1 0], evaluated at device pixel centre.
        u = Fraction(int(x), 1) + Fraction(1, 2) - (Fraction(int(y), 1) + Fraction(1, 2)) - Fraction(offset)
        lower = u.numerator // u.denominator
        if u.denominator == 1:
            allowed = {RED if lower % 2 == 0 else BLUE, RED if (lower - 1) % 2 == 0 else BLUE}
            ties += 1
        else:
            allowed = {RED if lower % 2 == 0 else BLUE}
            unique += 1
        assert actual in allowed, (path, key, actual, allowed, str(u))
    print(f'{path}: {unique} unique nearest samples + {ties} exact two-neighbour ties, all legal')


def check_primary(path, quad=False):
    data = dict(line.split(' => ', 1) for line in Path(path).read_text().splitlines() if ' => ' in line)
    keys = {f'matrix/{initial}/10/pixel/{pos}' for initial in range(3) for pos in range(16)}
    assert keys <= data.keys(), 'missing primary tie samples'
    for key in keys:
        # Every listed sample has u = column-row, an exact integer boundary.
        pos = int(key.rsplit('/', 1)[1])
        u = Fraction(pos % 8 - pos // 8)
        assert u.denominator == 1
        lower = int(u)
        left, right = ('0,255,0,255', '255,255,255,255') if quad and pos // 8 % 2 else (RED, BLUE)
        allowed = {left if lower % 2 == 0 else right, left if (lower - 1) % 2 == 0 else right}
        assert data[key] in allowed, (path, key, data[key], allowed)
    print(f'{path}: all {len(keys)} primary exact-tie samples are legal nearest texels')


if __name__ == '__main__':
    assert len(sys.argv) >= 2, __doc__
    if sys.argv[1] in ('--primary', '--primary-quad'):
        assert len(sys.argv) == 3
        check_primary(sys.argv[2], sys.argv[1] == '--primary-quad')
    else:
        for name in sys.argv[1:]:
            check(name)
