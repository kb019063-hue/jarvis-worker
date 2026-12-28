#!/usr/bin/env python3
"""Lander's unmodified asynchronous pla page vs Chromium, main and candidate.
Requires the Chromium dependencies installed by tools/watch/chrome.sh.
python3 tests/canvas/check_1108_async.py --main MAIN --candidate build/litebird
The browser's complete 454 readings, including its last sentinel, are required.
"""
import argparse
import os
from pathlib import Path
import subprocess

ROOT = Path(__file__).resolve().parents[2]


def run(command, **kwargs):
    result = subprocess.run([str(x) for x in command], cwd=ROOT, text=True,
                            capture_output=True, timeout=90, **kwargs)
    assert result.returncode == 0, (command, result.stdout, result.stderr)
    assert 'callbacks still due' not in result.stderr, result.stderr
    return result.stdout


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--main', type=Path, required=True)
    parser.add_argument('--candidate', type=Path, required=True)
    parser.add_argument('--expect-lost', type=int, default=0, help='2 reproduces the returned head')
    args = parser.parse_args()
    directory = ROOT / 'build/1108-async-trial'
    directory.mkdir(parents=True, exist_ok=True)
    page = ROOT / 'tests/canvas/1108-lander-pla.html'
    script = page.with_suffix('.js')
    sentinel = 'pla the end => reached'
    env = dict(os.environ, NODE_PATH=str(ROOT / 'build/reference/node_modules'))
    env['LD_LIBRARY_PATH'] = str(ROOT / 'build/reference/lib/lib') + ':' + env.get('LD_LIBRARY_PATH', '')
    outputs = {'chrome': run(['node', 'tests/canvas/1108-async-browser.cjs', page, script, sentinel], env=env)}
    for label, binary in [('main', args.main.resolve()), ('lot', args.candidate.resolve())]:
        outputs[label] = run([binary, '--run-script', script, page])
    answers = {}
    for label, output in outputs.items():
        (directory / f'pla.{label}').write_text(output)
        assert sentinel in output.splitlines(), (label, 'missing sentinel')
        answers[label] = dict(line.split(' => ', 1) for line in output.splitlines() if ' => ' in line)
    reference, before, after = (answers[s] for s in ['chrome', 'main', 'lot'])
    assert len(reference) == 454, len(reference)
    # Pixel lines depend on whether a pattern was returned. Compare each of the
    # browser's original questions, treating a missing answer as wrong, just as
    # tools/watch/compare.py does; never drop those conditional questions.
    lost = [q for q, a in reference.items() if before.get(q) == a and after.get(q) != a]
    mended = sum(before.get(q) != a and after.get(q) == a for q, a in reference.items())
    wrong_before = sum(before.get(q) != a for q, a in reference.items())
    wrong_after = sum(after.get(q) != a for q, a in reference.items())
    print(f'pla: {len(reference)} readings, main {wrong_before} wrong, candidate {wrong_after} wrong, {mended} mended, {len(lost)} LOST')
    for q in lost:
        print('LOST:', q, '| chrome', reference[q], '| main', before[q], '| candidate', after.get(q))
    assert len(lost) == args.expect_lost, lost


if __name__ == '__main__':
    main()
