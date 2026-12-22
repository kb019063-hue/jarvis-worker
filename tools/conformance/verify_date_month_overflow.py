#!/usr/bin/env python3
"""Check Date month normalization and year-window boundaries against integer arithmetic."""
import argparse
import os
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
        result.append(((2000, month, 1, 0, 0, 0, 0), str(day * 86400000), True))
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
        result.append(((year, month, 1, 0, 0, 0, 0), str(days_from_civil(0, month_exact % 12 + 1, 1) * 86400000), False))
    for month in ('1e308', '-1e308', '1.7976931348623157e308', '-1.7976931348623157e308'):
        result.append(((2000, month, 1, 0, 0, 0, 0), 'NaN', True))
    return result


def year_cases():
    # Phase 1343: the balanced-year cutoff. Expected values are exact
    # integer arithmetic, then the cutoff, then the finite-time clip.
    # Balanced years within +/-400000 keep the Phase 594/1332 behaviour;
    # past that only the measured reference window accepts: raw year
    # within +/-1000000, raw month within +/-10000000, balanced year
    # within [-1833334, 1833333] (the raw bounds composed with month
    # normalization). Node is marked as a control only where it agrees
    # with the integer answer; its day count for very negative balanced
    # years is a day late, so those cases are engine-only below.
    def D(year, month):
        return days_from_civil(year, month, 1)

    def expected(args):
        year, month, day, hour, minute, second, ms = args
        balanced = year + month // 12
        window = abs(year) <= 1000000 and abs(month) <= 10000000 and -1833334 <= balanced <= 1833333
        if abs(balanced) > 400000 and not window:
            return 'NaN'
        t = (days_from_civil(balanced, month % 12 + 1, day) * 86400000 + hour * 3600000
             + minute * 60000 + second * 1000 + ms)
        return str(t) if abs(t) <= 8640000000000000 else 'NaN'

    result = []

    def add(args, portable):
        result.append((args, expected(args), portable))

    # Raw year bound, hour cancelling the balanced year back to the epoch.
    for year, portable in [(400000, True), (400001, True), (500000, True), (1000000, True),
                           (1000001, True), (2000000, True), (-400001, False), (-500000, False),
                           (-1000000, False), (-1000001, True)]:
        add((year, 0, 1, -D(year, 1) * 24, 0, 0, 0), portable)
    # Hour cancelling to the finite-time bounds, and one hour past them.
    for year in (500000, 1000000):
        d = D(year, 1)
        add((year, 0, 1, (100000000 - d) * 24, 0, 0, 0), True)
        add((year, 0, 1, (-100000000 - d) * 24, 0, 0, 0), True)
        add((year, 0, 1, -d * 24 + 1, 0, 0, 0), True)
        add((year, 0, 1, (100000000 - d) * 24 + 1, 0, 0, 0), True)
    for year in (-500000, -1000000):
        d = D(year, 1)
        add((year, 0, 1, -d * 24, 0, 0, 0), False)
        add((year, 0, 1, (100000000 - d) * 24, 0, 0, 0), False)
        add((year, 0, 1, (-100000000 - d) * 24, 0, 0, 0), False)
        add((year, 0, 1, (100000000 - d) * 24 + 1, 0, 0, 0), True)
    # Day cancelling to the same targets.
    for year, portable in [(400001, True), (500000, True), (1000000, True),
                           (-500000, False), (-1000000, False)]:
        d = D(year, 1)
        add((year, 0, 1 - (d - 100000000), 0, 0, 0, 0), portable)
        add((year, 0, 1 - d, 0, 0, 0, 0), portable)
        add((year, 0, 1 - (d + 100000000), 0, 0, 0, 0), portable)
    # Minute, second, millisecond and split cancellations to the epoch.
    d = D(500000, 1)
    add((500000, 0, 1, 0, -d * 1440, 0, 0), True)
    add((500000, 0, 1, 0, 0, -d * 86400, 0), True)
    add((500000, 0, 1, 0, 0, 0, -d * 86400000), True)
    add((500000, 0, 1, -d * 24 + 1, -60, 0, 0), True)
    add((500000, 0, 1, -d * 24 - 1, 60, 0, 0), True)
    add((-500000, 0, 1, 0, -D(-500000, 1) * 1440, 0, 0), False)
    # Month door into and out of the window.
    add((1000000, 12, 1, -D(1000001, 1) * 24, 0, 0, 0), True)
    add((999999, 24, 1, -D(1000001, 1) * 24, 0, 0, 0), True)
    add((1000000, 10000000, 1, -D(1833333, 5) * 24, 0, 0, 0), True)
    add((1000000, 10000001, 1, -D(1833333, 6) * 24, 0, 0, 0), True)
    add((1000001, -1, 1, -D(1000000, 12) * 24, 0, 0, 0), True)
    add((1000001, -12, 1, -D(1000000, 1) * 24, 0, 0, 0), True)
    add((2000000, -2000004, 1, -D(1833333, 1) * 24, 0, 0, 0), True)
    add((-1000000, 34000000, 1, -D(1833333, 5) * 24, 0, 0, 0), True)
    add((-1000000, -10000000, 1, -D(-1833334, 9) * 24, 0, 0, 0), False)
    add((-1000000, -9999996, 1, -D(-1833333, 1) * 24, 0, 0, 0), False)
    add((1000000, 10000008, 1, -D(1833334, 1) * 24, 0, 0, 0), True)
    # Balanced years far past the window, reached by month alone.
    add((1000000, 360000000000000, 1, 0, 0, 0, 0), True)
    add((1000000, 360000000000000, 1, -D(30000001000000, 1) * 24, 0, 0, 0), False)
    # Controls: the finite-time bounds themselves and ordinary dates.
    add((275760, 8, 13, 0, 0, 0, 0), True)
    add((275760, 8, 14, 0, 0, 0, 0), True)
    add((-271821, 3, 20, 0, 0, 0, 0), True)
    add((-271821, 3, 19, 0, 0, 0, 0), True)
    add((1000000, 0, 1, 0, 0, 0, 0), True)
    add((400000, 0, 1, 0, 0, 0, 0), True)
    add((2024, 1, 29, 12, 30, 15, 250), True)
    add((1969, 11, 31, 23, 59, 59, 999), True)
    return result


def run(command, inputs):
    parts = []
    for args, _, _ in inputs:
        s = ','.join(str(a) for a in args)
        parts += [f'String(Date.UTC({s}))', f'String(new Date({s}).getTime())']
    script = "console.log('RESULT:'+ [" + ','.join(parts) + "].join('|'))"
    env = dict(os.environ)
    env['TZ'] = 'UTC0'
    p = subprocess.run([*command, script], text=True, capture_output=True, timeout=30, env=env)
    if p.returncode: raise RuntimeError(f'{command[0]} exited {p.returncode}: {p.stderr[:400]}')
    results = [line[7:].split('|') for line in p.stdout.splitlines() if line.startswith('RESULT:')]
    if len(results) != 1 or len(results[0]) != len(parts): raise RuntimeError(f'{command[0]}: incomplete results: {p.stdout[:300]}')
    return results[0]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--binary', default='build/litebird')
    parser.add_argument('--node', default='node')
    args = parser.parse_args()
    inputs = cases() + year_cases()
    try:
        actual, node = run([args.binary, '--run-js'], inputs), run([args.node, '-e'], inputs)
    except (OSError, subprocess.SubprocessError, RuntimeError) as exc:
        print(f'ERROR: {exc}', file=sys.stderr)
        return 1
    failures = node_failures = controls = 0
    for i, (case, expected, portable) in enumerate(inputs):
        for method in range(2):
            got, other = actual[i*2+method], node[i*2+method]
            if got != expected:
                failures += 1
                if failures <= 12: print(f'FAIL {case} {"UTC" if method == 0 else "ctor"}: litebird={got} expected={expected}; Node={other}')
            if portable:
                controls += 1
                node_failures += other != expected
    total = len(inputs) * 2
    print(f'{total-failures}/{total} date checks agree with integer arithmetic and the year window; Node agrees with {controls-node_failures}/{controls} portable controls')
    return int(bool(failures or node_failures))


if __name__ == '__main__':
    raise SystemExit(main())
