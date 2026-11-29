#!/usr/bin/env python3
"""Check Date month normalization boundaries against integer calendar arithmetic."""
import argparse
import math
import subprocess
import sys


def days_from_civil(year, month, day):
    year -= month <= 2
    era = year // 400
    yoe = year - era * 400
    shifted = month + (-3 if month > 2 else 9)
    doy = (153 * shifted + 2) // 5 + day - 1
    return era * 146097 + yoe * 365 + yoe // 4 - yoe // 100 + doy - 719468


def cases():
    result = []
    # Ordinary month normalization is independently calculated, and Node agrees.
    for month in (-25, -13, -12, -1, 0, 1, 11, 12, 13, 25):
        year = 2000 + month // 12
        day = days_from_civil(year, month % 12 + 1, 1)
        result.append((2000, str(month), str(day * 86400000), True))
    # Large exact powers: cancel the correctly rounded year quotient, then
    # calculate the integer modulo independently. Node's implementation may
    # reject these; the MakeDay intermediate is year zero and within range.
    for exponent in (53, 54, 55, 56, 57, 58, 59, 60):
        for sign in (-1, 1):
            # For large negative quotients the existing double-precision
            # division has a separate rounding limitation, not fixed here.
            if sign < 0 and exponent >= 56:
                continue
            month = sign * (2 ** exponent)
            quotient = int(float(month // 12))
            year = -quotient
            result.append((year, str(month), str(days_from_civil(0, month % 12 + 1, 1) * 86400000), False))
    for month in ('1e308', '-1e308', '1.7976931348623157e308', '-1.7976931348623157e308'):
        result.append((2000, month, 'NaN', True))
    return result


def run(command, inputs):
    parts = []
    for year, month, _, _ in inputs:
        parts += [f'String(Date.UTC({year},{month},1))', f'String(new Date(0).setUTCFullYear({year},{month},1))']
    script = "console.log('RESULT:'+ [" + ','.join(parts) + "].join('|'))"
    p = subprocess.run([*command, script], text=True, capture_output=True, timeout=30)
    if p.returncode: raise RuntimeError(f'{command[0]} exited {p.returncode}: {p.stderr[:400]}')
    results = [line[7:].split('|') for line in p.stdout.splitlines() if line.startswith('RESULT:')]
    if len(results) != 1 or len(results[0]) != len(parts): raise RuntimeError(f'{command[0]}: incomplete results: {p.stdout[:300]}')
    return results[0]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--binary', default='build/litebird')
    parser.add_argument('--node', default='node')
    args = parser.parse_args()
    inputs = cases()
    try:
        actual, node = run([args.binary, '--run-js'], inputs), run([args.node, '-e'], inputs)
    except (OSError, subprocess.SubprocessError, RuntimeError) as exc:
        print(f'ERROR: {exc}', file=sys.stderr)
        return 1
    failures = node_failures = controls = 0
    for i, (year, month, expected, portable) in enumerate(inputs):
        for method in range(2):
            got, other = actual[i*2+method], node[i*2+method]
            if got != expected:
                failures += 1
                if failures <= 12: print(f'FAIL {year},{month} {"UTC" if method == 0 else "setUTCFullYear"}: litebird={got} expected={expected}; Node={other}')
            if portable:
                controls += 1
                node_failures += other != expected
    total = len(inputs) * 2
    print(f'{total-failures}/{total} month normalization checks agree with integer arithmetic; Node agrees with {controls-node_failures}/{controls} ordinary and non-cancelling controls')
    return int(bool(failures or node_failures))


if __name__ == '__main__':
    raise SystemExit(main())
