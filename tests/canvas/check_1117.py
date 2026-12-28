#!/usr/bin/env python3
"""Chromium/main/candidate gradient factories, historical neighbours and PNGs.
PYTHONPATH=build/python python3 tests/canvas/check_1117.py --main MAIN --candidate build/litebird
Needs Chromium from tools/watch/chrome.sh and Pillow. Generated answers stay
under ignored build/1117-trial. No old expectation is re-recorded to pass.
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
    return dict(line.split(' => ', 1) for line in text.splitlines() if ' => ' in line)


def score(reference, before, after, label):
    assert set(reference) <= set(before) and set(reference) <= set(after), label
    lost = [k for k, v in reference.items() if before[k] == v and after[k] != v]
    mended = sum(before[k] != v and after[k] == v for k, v in reference.items())
    wrong = sum(after[k] != v for k, v in reference.items())
    print(f'{label}: {len(reference)} readings, {mended} mended, {len(lost)} LOST, {wrong} remaining wrong')
    assert not lost, lost
    return mended, wrong


def main():
    from PIL import Image
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--main', type=Path, required=True)
    parser.add_argument('--candidate', type=Path, required=True)
    args = parser.parse_args()
    directory = ROOT / 'build/1117-trial'
    (directory / 'watch/pm').mkdir(parents=True, exist_ok=True)
    baseline = directory / 'watch/pm/litebird'
    baseline.unlink(missing_ok=True)
    baseline.symlink_to(args.main.resolve())
    env = dict(os.environ, WATCH_SANDBOX=str(ROOT), WATCH_STATE=str(directory / 'watch'),
               TRY_LOT=str(args.candidate.resolve()))
    fixtures = [('factories', '1117-gradient-factories', 929),
                ('gradients', '1037-gradient', 505),
                ('patterns', '1108-pattern-factories', 110)]
    for label, source, count in fixtures:
        for suffix in ['html', 'js']:
            shutil.copy2(ROOT / f'tests/canvas/{source}.{suffix}', directory / f'{label}.{suffix}')
        page = directory / label
        run(['bash', 'tools/watch/try.sh', page], env=env)
        ref, before, after = (answers(page.with_suffix('.' + s).read_text()) for s in ['chrome', 'main', 'lot'])
        assert len(ref) == count, (label, len(ref))
        if label == 'factories':
            assert ref.get('gradient factories the end') == 'reached'
            assert before.get('gradient factories the end') == after.get('gradient factories the end') == 'reached'
        mended, wrong = score(ref, before, after, label)
        if label == 'factories':
            assert wrong == 0 and mended > 0
        if label == 'gradients':
            numeric = [k for k in ref if ' numeric ' in k]
            assert len(numeric) == 48
            assert all(before[k] == after[k] for k in numeric)
            print('all 48 historical interpolation readings unchanged')
    # Wider independent Lander generator. Its worker tail is asynchronous,
    # so grade precisely the 752 synchronous questions the browser gives;
    # real worker completion is asserted separately by the native suite.
    shutil.copy2(ROOT / 'tests/canvas/gen_1037_lander.py', directory / 'gen_grad.py')
    result = subprocess.run(['python3', 'gen_grad.py'], cwd=directory, capture_output=True, text=True)
    assert result.returncode == 0, result.stderr
    run(['bash', 'tools/watch/try.sh', directory / 'grad'], env=env)
    ref, before, after = (answers((directory / 'grad').with_suffix('.' + s).read_text()) for s in ['chrome', 'main', 'lot'])
    assert len(ref) == 752, len(ref)
    score(ref, before, after, 'Lander gradients')
    env['NODE_PATH'] = str(ROOT / 'build/reference/node_modules')
    env['LD_LIBRARY_PATH'] = str(ROOT / 'build/reference/lib/lib') + ':' + env.get('LD_LIBRARY_PATH', '')
    page = ROOT / 'tests/canvas/1117-gradient-pixels.html'
    for label, binary in [('main', args.main.resolve()), ('candidate', args.candidate.resolve())]:
        run([binary, '--render-png', directory / f'{label}.png', page])
    run(['node', 'tests/canvas/1001-browser-pixels.cjs', page, directory / 'browser.png'], env=env)
    images = {label: Image.open(directory / f'{label}.png').convert('RGBA') for label in ['main', 'candidate', 'browser']}
    assert all(i.size == (800, 600) for i in images.values())
    before, after, ref = (list(images[s].getdata()) for s in ['main', 'candidate', 'browser'])
    mended = sum(a != r and b == r for a, b, r in zip(before, after, ref))
    lost = sum(a == r and b != r for a, b, r in zip(before, after, ref))
    assert after == ref and mended == 4800 and lost == 0, (mended, lost)
    assert images['main'].crop((0, 0, 120, 20)).tobytes() == images['candidate'].crop((0, 0, 120, 20)).tobytes()
    assert images['main'].crop((120, 0, 240, 20)).tobytes() == images['candidate'].crop((120, 0, 240, 20)).tobytes()
    print('actual PNG: 480000/480000 exact, 4800 mended, 0 LOST; old instance bands unchanged')
    for source in ['1037-gradient', '1108-pattern-pixels']:
        page = ROOT / f'tests/canvas/{source}.html'
        for label, binary in [('main', args.main.resolve()), ('candidate', args.candidate.resolve())]:
            run([binary, '--render-png', directory / f'{source}-{label}.png', page])
        run(['node', 'tests/canvas/1001-browser-pixels.cjs', page, directory / f'{source}-browser.png'], env=env)
        legacy = {label: Image.open(directory / f'{source}-{label}.png').convert('RGBA')
                  for label in ['main', 'candidate', 'browser']}
        assert all(i.size == (800, 600) for i in legacy.values())
        # These doors already landed: require whole-image parity, not positive
        # mending against a historical pre-interface baseline that is no longer main.
        assert legacy['main'].tobytes() == legacy['candidate'].tobytes(), source
        assert legacy['candidate'].tobytes() == legacy['browser'].tobytes(), source
        print(f'{source} actual PNG: 480000/480000 exact, byte-identical to main, 0 LOST')


if __name__ == '__main__':
    main()
