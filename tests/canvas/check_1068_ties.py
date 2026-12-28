#!/usr/bin/env python3
"""Check every output against the Fraction-generated nearest-texel sets.
Usage: check_1068_ties.py generated-ties.js OUTPUT [OUTPUT ...]
The generator is Lander's independent rational-coordinate oracle; no renderer
or browser choice computes the allowed sets. Off-boundary pixels have exactly
one legal answer. Ties have only their named two or four neighbours.
"""
import json
from pathlib import Path
import re
import sys


def main():
    assert len(sys.argv) >= 3, __doc__
    cases = json.loads(re.search(r'var CASES = (.*?);\nfunction C',
                                Path(sys.argv[1]).read_text(), re.S).group(1))
    expected = {}
    ties = unique = 0
    for name, matrix, pixels in cases:
        for road in ("the pattern's transform", "the context's transform"):
            for i, legal in enumerate(pixels):
                kind = 'tie' if len(legal) > 1 else 'off'
                key = f'ties {kind} | {name} | {road} | {i % 8},{i // 8}'
                if kind == 'tie':
                    key += ' of ' + ' '.join(legal)
                    ties += 1
                else:
                    unique += 1
                assert key not in expected
                expected[key] = legal
    assert (unique, ties) == (4864, 3072), (unique, ties)
    for output in sys.argv[2:]:
        actual = dict(line.split(' => ', 1) for line in Path(output).read_text().splitlines() if ' => ' in line)
        assert actual.pop('ties the end') == 'reached'
        assert actual.keys() == expected.keys(), (output, 'missing/unexpected samples')
        for key, legal in expected.items():
            assert actual[key] in legal, (output, key, actual[key], legal)
        print(f'{output}: {unique} unique nearest samples + {ties} exact ties, all legal')


if __name__ == '__main__':
    main()
