#!/usr/bin/env python3
"""Check 24:00 ISO-like parsing against arithmetic and Node."""
import argparse
import datetime
import json
import subprocess
import sys


def cases():
    result = []
    for date in ('2024-02-29', '2000-12-31'):
        start = datetime.datetime.fromisoformat(date).replace(tzinfo=datetime.timezone.utc)
        base = int(start.timestamp() * 1000)
        for hour in (0, 23, 24):
            for minute in (0, 1, 59):
                for second in (0, 1):
                    for frac in ('', '.000', '.0000', '.0001', '.000001', '.0100', '.1000', '.9999'):
                        for suffix, offset in (('Z', 0), ('+02:30', 150), ('-05:45', -345)):
                            text = f'{date}T{hour:02}:{minute:02}:{second:02}{frac}{suffix}'
                            invalid = hour == 24 and (minute or second or any(c != '0' for c in frac[1:]))
                            ms = int((frac[1:] + '000')[:3]) if frac else 0
                            expected = 'NaN' if invalid else str(base + ((hour * 60 + minute - offset) * 60 + second) * 1000 + ms)
                            result.append((text, expected))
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
    inputs = cases()
    failures = 0
    try:
        for offset in range(0, len(inputs), 64):
            batch = inputs[offset:offset + 64]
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
    total = 2 * len(inputs)
    print(f'{total - failures}/{total} Date end-of-day checks agree with arithmetic and Node')
    return int(failures != 0)


if __name__ == '__main__':
    raise SystemExit(main())
