#!/usr/bin/env python3
"""Pinned, interleaved main/copy/candidate runs of Lander's exact fill timing page.
Run alone, after builds/fuzz/browser tests exit. Every row and binary hash is
printed; no performance result is inferred from an overlapping test run.
"""
import argparse
import hashlib
import json
from pathlib import Path
import re
import shutil
import statistics
import subprocess

ROOT = Path(__file__).resolve().parents[2]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--main', type=Path, required=True)
    parser.add_argument('--candidate', type=Path, required=True)
    parser.add_argument('--rounds', type=int, default=5)
    parser.add_argument('--cpu', type=int, default=0)
    args = parser.parse_args()
    directory = ROOT / 'build/1068-fill-cost'
    directory.mkdir(parents=True, exist_ok=True)
    copy = directory / 'main-copy'
    shutil.copy2(args.main.resolve(), copy)
    binaries = {'main': args.main.resolve(), 'copy': copy, 'candidate': args.candidate.resolve()}
    hashes = {k: hashlib.sha256(v.read_bytes()).hexdigest() for k, v in binaries.items()}
    assert hashes['main'] == hashes['copy']
    print(json.dumps({'sha256': hashes, 'cpu': args.cpu, 'rounds': args.rounds}), flush=True)
    rows = {label: {} for label in binaries}
    for turn in range(args.rounds + 1):
        labels = list(binaries)
        labels = labels[turn % 3:] + labels[:turn % 3]
        for label in labels:
            result = subprocess.run(['taskset', '-c', str(args.cpu), str(binaries[label]), '--run-script',
                                     str(ROOT / 'tests/canvas/1068-fill-cost.js'),
                                     str(ROOT / 'tests/canvas/1068-fill-cost.html')],
                                    text=True, capture_output=True, timeout=120, check=True)
            parsed = dict((name, (value, int(ms))) for name, value, ms in
                          re.findall(r'^t1068 (.*?) => (.*?) in (\d+) ms$', result.stdout, re.M))
            assert len(parsed) == 19, (label, result.stdout, result.stderr)
            print(json.dumps({'round': turn, 'warmup': turn == 0, 'binary': label, 'rows': parsed}), flush=True)
            if turn:
                for name, (value, ms) in parsed.items():
                    rows[label].setdefault(name, []).append(ms)
    assert rows['main'].keys() == rows['copy'].keys() == rows['candidate'].keys()
    for name in rows['main']:
        samples = {k: v[name] for k, v in rows.items()}
        medians = {k: statistics.median(v) for k, v in samples.items()}
        print(json.dumps({'row': name, 'samples_ms': samples, 'median_ms': medians,
                          'candidate_vs_main_percent': 100 * (medians['candidate'] / medians['main'] - 1)
                          if medians['main'] else None}), flush=True)


if __name__ == '__main__':
    main()
