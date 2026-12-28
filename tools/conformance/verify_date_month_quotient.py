#!/usr/bin/env python3
"""Check large Date month quotient rounding against exact integer arithmetic."""
import argparse
import random
import subprocess
import sys
from verify_date_month_overflow import days_from_civil, run


def cases():
    result = []
    def add(month):
        # Month is a binary64-representable integer in signed 64-bit range.
        # ECMA-262 MakeDay converts floor(month/12) to binary64 before adding.
        quotient = int(float(month // 12))
        year = -quotient
        expected = days_from_civil(0, month % 12 + 1, 1) * 86400000
        result.append((year, str(month), str(expected), False))
    for power in range(53, 63):
        add(-(2 ** power))
        add(2 ** power)
    add(-(2 ** 63))
    r = random.Random(603)
    for _ in range(80):
        add(int(float(r.randrange(-(2 ** 62), 2 ** 62))))
    for month in (-25, -13, -12, -1, 0, 1, 11, 12, 13, 25):
        y = 2000 + month // 12
        expected = days_from_civil(y, month % 12 + 1, 1) * 86400000
        result.append((2000, str(month), str(expected), True))
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--binary', default='build/litebird')
    parser.add_argument('--node', default='node')
    args = parser.parse_args()
    inputs = cases()
    failures = controls = node_bad = 0
    try:
        for offset in range(0, len(inputs), 48):
            batch = inputs[offset:offset + 48]
            actual = run([args.binary, '--run-js'], batch)
            node = run([args.node, '-e'], batch)
            for i, (year, month, expected, portable) in enumerate(batch):
                for method in range(2):
                    got, other = actual[2*i+method], node[2*i+method]
                    if got != expected:
                        failures += 1
                        if failures <= 12:
                            print(f'FAIL {year},{month} {"UTC" if method == 0 else "setUTCFullYear"}: litebird={got} expected={expected}; Node={other}')
                    if portable:
                        controls += 1
                        node_bad += other != expected
    except (OSError, subprocess.SubprocessError, RuntimeError) as exc:
        print(f'ERROR: {exc}', file=sys.stderr)
        return 1
    total = len(inputs) * 2
    print(f'{total-failures}/{total} month quotient checks agree with exact integer arithmetic; Node agrees with {controls-node_bad}/{controls} ordinary controls')
    return int(bool(failures or node_bad))


if __name__ == '__main__':
    raise SystemExit(main())
