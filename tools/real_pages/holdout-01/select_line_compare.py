#!/usr/bin/env python3
"""Compare exact paired geometry, not a full-frame RGBA oracle."""
import json
import math
import sys
from pathlib import Path

CASES = ('default', 'margin', 'align', 'both', 'text')
LENGTHS = {'paragraph': 4, 'label': 8, 'select': 8, 'marker': 3}
KEYS = {f'{case} {kind}' for case in CASES for kind in ('paragraph', 'label', 'marker')}
KEYS |= {f'{case} select' for case in CASES if case != 'text'}


def read(path):
    data = {}
    for line in Path(path).read_text().splitlines():
        if ' => ' not in line:
            continue
        key, value = line.split(' => ', 1)
        if key not in KEYS or key in data:
            raise ValueError('unexpected or duplicate observation: ' + key)
        data[key] = json.loads(value)
    if set(data) != KEYS:
        raise ValueError(f'missing observations: {sorted(KEYS - set(data))}')
    for key, values in data.items():
        size = LENGTHS[key.split()[1]]
        if not isinstance(values, list) or len(values) != size or any(
            isinstance(v, bool) or not isinstance(v, (float, int)) or not math.isfinite(v) for v in values
        ):
            raise ValueError('invalid geometry: ' + key)
    return data


def marker_errors(data):
    errors = []
    for case in CASES:
        for kind in ('paragraph', 'label') + (() if case == 'text' else ('select',)):
            v = data[f'{case} {kind}']; half = len(v) // 2
            if v[:half] != v[half:]:
                errors.append(f'{case} {kind}: marker changed geometry')
        if data[f'{case} marker'][1:] != [0, 0]:
            errors.append(f'{case}: marker has nonzero dimensions')
    return errors


def compare(reference, engine):
    errors = [f'{side}: {e}' for side, data in (('reference', reference), ('engine', engine))
              for e in marker_errors(data)]
    differences = [key for key in sorted(KEYS) if reference[key] != engine[key]]
    return errors, differences


def main():
    if len(sys.argv) != 3:
        print(f'usage: {sys.argv[0]} REFERENCE ENGINE', file=sys.stderr)
        return 2
    try:
        ref, engine = map(read, sys.argv[1:])
        errors, differences = compare(ref, engine)
        for e in errors:
            print('INVALID:', e)
        for key in differences:
            print(f'{key}: reference={ref[key]} engine={engine[key]}')
        print(f'{len(differences)} exact geometry differences; {len(errors)} marker failures')
        return 2 if errors else int(bool(differences))
    except (OSError, ValueError) as e:
        print(f'invalid input: {e}', file=sys.stderr)
        return 2


if __name__ == '__main__':
    sys.exit(main())
