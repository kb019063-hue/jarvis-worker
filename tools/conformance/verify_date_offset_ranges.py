#!/usr/bin/env python3
"""Check ISO-like Date timezone offset ranges against arithmetic and Node."""
import argparse
import datetime
import json
import subprocess
import sys


def cases():
    result = []
    for date in ('2024-03-05T12:34:56.789', '2000-01-01T00:00:00.000'):
        base = datetime.datetime.fromisoformat(date).replace(tzinfo=datetime.timezone.utc)
        epoch = int(base.timestamp() * 1000)
        for sign in ('+', '-'):
            for hour in (0, 1, 12, 23, 24, 25, 99):
                for minute in (0, 1, 30, 59, 60, 61, 99):
                    for separator in (':', ''):
                        s = f'{date}{sign}{hour:02}{separator}{minute:02}'
                        expected = 'NaN' if hour > 23 or minute > 59 else str(
                            epoch - (1 if sign == '+' else -1) * (hour * 60 + minute) * 60000)
                        result.append((s, expected))
    return result


def run(command, inputs):
    script = "console.log('RESULT:'+[" + ','.join(
        f'String(Date.parse({json.dumps(s)})),String(new Date({json.dumps(s)}).getTime())'
        for s, _ in inputs) + "].join('|'))"
    p = subprocess.run([*command, script], text=True, capture_output=True, timeout=30)
    if p.returncode:
        raise RuntimeError(f'{command[0]} exited {p.returncode}: {p.stderr[:300]}')
    results = [line[7:].split('|') for line in p.stdout.splitlines() if line.startswith('RESULT:')]
    if len(results) != 1 or len(results[0]) != 2 * len(inputs):
        raise RuntimeError(f'{command[0]}: missing or incomplete results: {p.stdout[:300]}')
    return results[0]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--binary', default='build/litebird')
    parser.add_argument('--node', default='node')
    args = parser.parse_args()
    all_cases = cases()
    failures = 0
    try:
        for offset in range(0, len(all_cases), 64):
            batch = all_cases[offset:offset + 64]
            actual = run([args.binary, '--run-js'], batch)
            node = run([args.node, '-e'], batch)
            for i, (text, expected) in enumerate(batch):
                for method in range(2):
                    got, other = actual[2*i+method], node[2*i+method]
                    if got != expected or other != expected:
                        failures += 1
                        if failures <= 12:
                            print(f'FAIL {text} {"parse" if method == 0 else "constructor"}: '
                                  f'litebird={got} Node={other} expected={expected}')
    except (OSError, subprocess.SubprocessError, RuntimeError) as exc:
        print(f'ERROR: {exc}', file=sys.stderr)
        return 1
    total = 2 * len(all_cases)
    print(f'{total - failures}/{total} Date offset checks agree with arithmetic and Node')
    return int(failures != 0)


if __name__ == '__main__':
    raise SystemExit(main())
