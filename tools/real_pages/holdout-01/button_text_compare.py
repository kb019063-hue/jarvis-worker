#!/usr/bin/env python3
"""Compare text-only probe screenshots, exact RGBA, with a per-row regression gate.

Usage: button_text_compare.py REFERENCE BASELINE CANDIDATE [--require-equal]
By default exits nonzero if any row or outside region gets worse; this does NOT
mean the images are equal. --require-equal additionally requires zero differences
in the candidate's entire frame. Each disjoint row includes its ink and box.
"""
import argparse
import json
from pathlib import Path
from pixel_diagnostic import compare

ROWS = {f'row-{y}': [0, y-3, 350, y+29] for y in (10, 45, 80, 115, 150, 185)}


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
