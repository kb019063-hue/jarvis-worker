#!/usr/bin/env python3
"""Independent browser/main/candidate shared getLineDash and no-loss controls.
PYTHONPATH=build/python python3 tests/canvas/check_1139.py --main MAIN --candidate build/litebird
Requires the browser installed by tools/watch/chrome.sh and Pillow. Generated
answers/PNGs stay in ignored build/1139-trial; no expectations are re-recorded.
"""
import argparse
import os
from pathlib import Path
import shutil
import subprocess

ROOT = Path(__file__).resolve().parents[2]


def run(command, **kwargs):
    result = subprocess.run([str(x) for x in command], cwd=ROOT, text=True,
                            capture_output=True, timeout=240, **kwargs)
    assert result.returncode == 0, (command, result.stdout, result.stderr)
    assert 'callbacks still due' not in result.stderr, result.stderr
    return result.stdout


def answers(text):
    rows = [line.split(' => ', 1) for line in text.splitlines() if ' => ' in line]
    assert len(rows) == len(dict(rows)), 'duplicate question'
    return dict(rows)


def score(reference, before, after, label):
    assert set(reference) <= set(before) and set(reference) <= set(after), label
    lost = [k for k, v in reference.items() if before[k] == v and after[k] != v]
    mended = sum(before[k] != v and after[k] == v for k, v in reference.items())
    wrong = sum(after[k] != v for k, v in reference.items())
    print(f'{label}: {len(reference)} readings, {mended} mended, {len(lost)} LOST, {wrong} remaining wrong', flush=True)
    assert not lost, lost
    return mended, wrong


def main():
    from PIL import Image
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--main', type=Path, required=True)
    p.add_argument('--candidate', type=Path, required=True)
    args = p.parse_args()
    directory = ROOT / 'build/1139-trial'
    (directory / 'watch/pm').mkdir(parents=True, exist_ok=True)
    baseline = directory / 'watch/pm/litebird'
    baseline.unlink(missing_ok=True)
    baseline.symlink_to(args.main.resolve())
    env = dict(os.environ, WATCH_SANDBOX=str(ROOT), WATCH_STATE=str(directory / 'watch'),
               TRY_LOT=str(args.candidate.resolve()))
    fixtures = [('dash', '1139-line-dash', 143),
                ('measure', '1127-measure-text', 151),
                ('metrics', '1019-textmetrics', 634),
                ('gradients', '1117-gradient-factories', 929),
                ('patterns', '1108-pattern-factories', 110)]
    for label, source, count in fixtures:
        for suffix in ['html', 'js']:
            shutil.copy2(ROOT / f'tests/canvas/{source}.{suffix}', directory / f'{label}.{suffix}')
        page = directory / label
        run(['bash', 'tools/watch/try.sh', page], env=env)
        ref, before, after = (answers(page.with_suffix('.' + s).read_text()) for s in ['chrome', 'main', 'lot'])
        assert len(ref) == count, (label, len(ref))
        mended, wrong = score(ref, before, after, label)
        if label == 'dash':
            assert ref['dash read the end'] == before['dash read the end'] == after['dash read the end'] == 'reached'
            assert mended == 1 and wrong == 0
            remaining = {k for k in ref if after[k] != ref[k]}
            assert remaining == set(), remaining
            assert before['off snapshot survives reset'] != ref['off snapshot survives reset']
            assert after['off snapshot survives reset'] == ref['off snapshot survives reset']
            numeric = [k for k in ref if ' numeric ' in k and 'snapshot' not in k]
            assert len(numeric) == 30
            changed_numeric = {k for k in numeric if before[k] != after[k]}
            assert changed_numeric == set(), changed_numeric
            assert all(after[k] == ref[k] for k in numeric)
            print('all 30 native dash state readings unchanged; offscreen reset mends the snapshot reading', flush=True)
        else:
            assert before == after, label
        if label == 'metrics':
            numeric = [k for k in ref if ' numeric ' in k]
            assert len(numeric) == 360, len(numeric)
            assert all(before[k] == after[k] for k in numeric)
            print(f'all {len(numeric)} historical renderer readings unchanged', flush=True)
    env['NODE_PATH'] = str(ROOT / 'build/reference/node_modules')
    env['LD_LIBRARY_PATH'] = str(ROOT / 'build/reference/lib/lib') + ':' + env.get('LD_LIBRARY_PATH', '')
    for source in ['1139-line-dash-pixels', '1127-measure-pixels', '1019-textmetrics', '1117-gradient-pixels', '1108-pattern-pixels']:
        page = ROOT / f'tests/canvas/{source}.html'
        for label, binary in [('main', args.main.resolve()), ('candidate', args.candidate.resolve())]:
            run([binary, '--render-png', directory / f'{source}-{label}.png', page])
        run(['node', 'tests/canvas/1001-browser-pixels.cjs', page, directory / f'{source}-browser.png'], env=env)
        images = {label: Image.open(directory / f'{source}-{label}.png').convert('RGBA') for label in ['main', 'candidate', 'browser']}
        assert all(i.size == (800, 600) for i in images.values())
        before, after, ref = (list(images[s].getdata()) for s in ['main', 'candidate', 'browser'])
        mended = sum(a != r and b == r for a, b, r in zip(before, after, ref))
        lost = sum(a == r and b != r for a, b, r in zip(before, after, ref))
        assert after == ref and lost == 0, (source, mended, lost)
        if source == '1139-line-dash-pixels':
            assert mended == 0, mended
            assert images['main'].crop((0, 0, 320, 20)).tobytes() == images['candidate'].crop((0, 0, 320, 20)).tobytes()
            assert images['main'].crop((0, 20, 160, 100)).tobytes() == images['candidate'].crop((0, 20, 160, 100)).tobytes()
        else:
            assert before == after, source
        print(f'{source} actual PNG: 480000/480000 exact, {mended} mended, 0 LOST', flush=True)


if __name__ == '__main__':
    main()
