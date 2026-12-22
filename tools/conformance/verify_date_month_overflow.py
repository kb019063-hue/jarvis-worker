#!/usr/bin/env python3
"""Check Date month normalization boundaries against integer calendar arithmetic."""
import argparse
import random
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
    # Phase 1332 took the negative exponents Phase 594 excluded: on the
    # integer-valued doubles the engine receives, the binary64 division and
    # the exact integer quotient rounded to a double agree (measured there
    # over cancelling cases to 2^119, both signs, both doors), so no sign
    # is excluded any longer.
    cancelling = []

    def add_cancelling(month_exact):
        quotient = int(float(month_exact // 12))
        cancelling.append((-quotient, str(month_exact)))

    for exponent in range(53, 71):
        for sign in (-1, 1):
            add_cancelling(sign * (2 ** exponent))
    # Sampled cancelling months at the widths the division path serves
    # (|month| >= 2^63), both signs, fixed seed: the month the engine
    # receives is the double the literal rounds to, and the oracle inverts
    # that same double, never the wider integer it was sampled from.
    rng = random.Random(1332)
    for bits in (63, 80, 100, 119):
        for _ in range(6):
            sampled = rng.getrandbits(bits) | (1 << (bits - 1))
            for sign in (1, -1):
                add_cancelling(int(float(sign * sampled)))
    for year, month in cancelling:
        month_exact = int(month)
        result.append((year, month, str(days_from_civil(0, month_exact % 12 + 1, 1) * 86400000), False))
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
