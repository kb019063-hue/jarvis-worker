#!/usr/bin/env python3
"""Compare a fractional-size sweep: REFERENCE BASELINE CANDIDATE [--require-equal].

Reject any row or outside regression, even if other rows improve. The default
is a non-regression check, not equality; --require-equal requires full RGBA
frame equality in addition. Rows are deliberately disjoint.
"""
import argparse
import json
from pathlib import Path
from pixel_diagnostic import compare

ROWS = {str(12 + i / 4): [0, y - 2, 350, y + 30]
        for i, y in enumerate(range(10, 291, 35))}


def report(reference, baseline, candidate, require_equal=False):
    before = compare(reference, baseline, ROWS)
    after = compare(reference, candidate, ROWS)
    if before['size'] != [800, 600] or after['size'] != [800, 600]:
        raise ValueError('probe expects an 800 by 600 viewport')
    rows = {name: {'before': before['regions'][name]['different_pixels'],
                   'after': after['regions'][name]['different_pixels']} for name in ROWS}
    result = {'rows': rows, 'outside_before': before['outside_region_union'],
              'outside_after': after['outside_region_union'],
              'total_before': before['different_pixels'], 'total_after': after['different_pixels']}
    regression = (result['outside_after'] > result['outside_before'] or
                  any(row['after'] > row['before'] for row in rows.values()))
    return result, regression or (require_equal and result['total_after'] != 0)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('reference', type=Path)
    parser.add_argument('baseline', type=Path)
    parser.add_argument('candidate', type=Path)
    parser.add_argument('--require-equal', action='store_true')
    args = parser.parse_args()
    try:
        result, failed = report(args.reference, args.baseline, args.candidate, args.require_equal)
    except (OSError, ValueError) as e:
        parser.exit(2, f'{e}\n')
    print(json.dumps(result, indent=2))
    if failed:
        parser.exit(1, 'probe regression or strict equality unmet\n')


if __name__ == '__main__':
    main()
