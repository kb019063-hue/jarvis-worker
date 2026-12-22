#!/usr/bin/env python3
"""Verify bounded legacy Date fields, separating engine policy from Node."""
import argparse
import json
import subprocess
import sys

BASE = 1709632800000  # 2024-03-05T10:00:00Z


def cases():
    result = []
    def add(text, expected, portable=False):
        result.append((text, 'NaN' if expected is None else str(expected), portable))
    # The legacy format is implementation-defined. These short valid forms
    # are controls which Node also accepts.
    add('Mar 5 2024 10:00:00 GMT', BASE, True)
    add('Mar 5 2024 10:59:59 GMT', BASE + 3599000, True)
    add('Mar 5 2024 10:00:00 GMT+0530', BASE - 330 * 60000, True)
    add('Mar 5 2024 10:00:00 GMT-0500', BASE + 300 * 60000, True)
    for digits in ('2147483648', '4294967296', '4294967297', '9' * 80):
        for field in ('minute', 'second', 'offset'):
            for leading in ('', '0000'):
                value = leading + digits
                text = {'minute': f'Mar 5 2024 10:{value}:00 GMT',
                        'second': f'Mar 5 2024 10:00:{value} GMT',
                        'offset': f'Mar 5 2024 10:00:00 GMT+{value}'}[field]
                add(text, None)
    for length in (4, 10, 80):
        zeros = '0' * length
        add(f'Mar 5 2024 10:{zeros}:00 GMT', BASE)
        add(f'Mar 5 2024 10:00:{zeros} GMT', BASE)
        # The browser accepts at most four digits without a colon, even zeroes.
        add(f'Mar 5 2024 10:00:00 GMT+{zeros}', BASE if length <= 4 else None)
    # The old signed-int boundary controls are outside the browser's grammar.
    add('Mar 5 2024 10:00:00 GMT+2147483647', None)
    add('Mar 5 2024 10:00:00 GMT-2147483647', None)
    return result


def run(command, inputs):
    script = "console.log('RESULT:'+[" + ','.join(
        f'String(Date.parse({json.dumps(s)})),String(new Date({json.dumps(s)}).getTime())'
        for s, _, _ in inputs) + "].join('|'))"
    p = subprocess.run([*command, script], text=True, capture_output=True, timeout=30)
    if p.returncode:
        raise RuntimeError(f'{command[0]} exited {p.returncode}: {p.stderr[:300]}')
    results = [line[7:].split('|') for line in p.stdout.splitlines() if line.startswith('RESULT:')]
    if len(results) != 1 or len(results[0]) != 2 * len(inputs):
        raise RuntimeError(f'{command[0]}: missing/incomplete output: {p.stdout[:300]}')
    return results[0]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--binary', default='build/litebird')
    parser.add_argument('--node', default='node')
    args = parser.parse_args()
    inputs = cases()
    try:
        actual = run([args.binary, '--run-js'], inputs)
        node = run([args.node, '-e'], inputs)
    except (OSError, subprocess.SubprocessError, RuntimeError) as exc:
        print(f'ERROR: {exc}', file=sys.stderr)
        return 1
    bad, node_bad, controls = 0, 0, 0
    for i, (text, expected, portable) in enumerate(inputs):
        for method in range(2):
            got, other = actual[2*i+method], node[2*i+method]
            if got != expected:
                bad += 1
                if bad <= 10: print(f'FAIL {text} {"parse" if method == 0 else "constructor"}: got={got} expected={expected}; Node={other}')
            if portable:
                controls += 1
                node_bad += other != expected
    total = 2 * len(inputs)
    print(f'{total-bad}/{total} legacy Date engine-policy checks passed; Node agrees with {controls-node_bad}/{controls} ordinary controls')
    return int(bool(bad or node_bad))


if __name__ == '__main__':
    raise SystemExit(main())
