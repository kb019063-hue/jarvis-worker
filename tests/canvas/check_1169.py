#!/usr/bin/env python3
"""Independent Chromium/main/candidate trials for Phase 1169.
python3 tests/canvas/check_1169.py --main MAIN --candidate build/litebird
The removed-frame control must preserve all browser-correct main readings;
the three lifecycle regressions from the first heads are fixed, not waived.
Requires the browser installed by tools/watch/chrome.sh and Pillow.
"""
import argparse
import os
from pathlib import Path
import shutil
import subprocess

ROOT = Path(__file__).resolve().parents[2]


def run(command, **kwargs):
    r = subprocess.run([str(x) for x in command], cwd=ROOT, text=True,
                       capture_output=True, timeout=240, **kwargs)
    assert r.returncode == 0, (command, r.stdout, r.stderr)
    assert 'callbacks still due' not in r.stderr and 'time limit' not in r.stderr, r.stderr
    return r.stdout


def answers(text):
    rows = [s.split(' => ', 1) for s in text.splitlines() if ' => ' in s]
    assert rows and len(rows) == len(dict(rows)), 'missing/duplicate readings'
    return dict(rows)


def main():
    from PIL import Image
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--main', type=Path, required=True)
    p.add_argument('--candidate', type=Path, required=True)
    args = p.parse_args()
    directory = ROOT / 'build/1169-trial'
    (directory / 'watch/pm').mkdir(parents=True, exist_ok=True)
    baseline = directory / 'watch/pm/litebird'
    baseline.unlink(missing_ok=True)
    baseline.symlink_to(args.main.resolve())
    env = dict(os.environ, WATCH_SANDBOX=str(ROOT), WATCH_STATE=str(directory / 'watch'),
               TRY_LOT=str(args.candidate.resolve()))
    fixtures = [('coordinates', '1169-path-coordinates', 269), ('boundaries', '1154-path-boundaries', 143),
                ('dash', '1139-line-dash', 143), ('measure', '1127-measure-text', 151),
                ('metrics', '1019-textmetrics', 634), ('gradients', '1117-gradient-factories', 929),
                ('patterns', '1108-pattern-factories', 110)]
    for label, source, count in fixtures:
        for suffix in ['html', 'js']:
            shutil.copy2(ROOT / f'tests/canvas/{source}.{suffix}', directory / f'{label}.{suffix}')
        page = directory / label
        run(['bash', 'tools/watch/try.sh', page], env=env)
        ref, before, after = (answers(page.with_suffix('.' + s).read_text()) for s in ['chrome', 'main', 'lot'])
        assert len(ref) == count and set(ref) == set(before) == set(after), label
        lost = [k for k, v in ref.items() if before[k] == v and after[k] != v]
        mended = sum(before[k] != v and after[k] == v for k, v in ref.items())
        wrong = sum(after[k] != v for k, v in ref.items())
        print(f'{label}: {count} readings, {mended} mended, {len(lost)} LOST, {wrong} remaining wrong', flush=True)
        assert not lost, lost
        if label == 'coordinates':
            assert mended == 156 and wrong == 0
            native = [k for k in ref if (' native vector ' in k and not k.endswith(('undefined', 'numeric array'))) or k.startswith(('html native ', 'off native '))]
            assert len(native) == 92 and all(before[k] == after[k] for k in native)
            print('all 92 primitive numeric/state readings unchanged; undefined and arrays follow IDL conversion', flush=True)
        else:
            assert before == after, label
    # Keep the original 17 questions intact: no row-based waiver of any loss.
    # Saved offscreen operations run after removal; HTML path state is lost.
    page = directory / 'removed-frame'
    shutil.copy2(ROOT / 'tests/canvas/1169-path-coordinates.html', page.with_suffix('.html'))
    shutil.copy2(ROOT / 'tests/canvas/1169-removed-frame.js', page.with_suffix('.js'))
    ref = answers(run(['bash', 'tools/watch/chrome.sh', page.with_suffix('.html'), page.with_suffix('.js')]))
    before, after = (answers(run([binary.resolve(), '--run-script', page.with_suffix('.js'), page.with_suffix('.html')])) for binary in [args.main, args.candidate])
    assert len(ref) == 17 and set(ref) == set(before) == set(after)
    lost = {k for k in ref if before[k] == ref[k] and after[k] != ref[k]}
    mended = sum(before[k] != v and after[k] == v for k, v in ref.items())
    assert not lost, lost
    assert mended == 7
    assert {k for k in ref if after[k] != ref[k]} == {'html removed measure control', 'off removed measure control'}
    print('removed-frame CONTROL: 17 readings, 7 mended, 0 LOST (2 unchanged measureText faults)', flush=True)
    for k in sorted(ref):
        print(f'  {k}: browser={ref[k]}, main={before[k]}, candidate={after[k]}')
    page = directory / 'coordinate-lifetime'
    shutil.copy2(ROOT / 'tests/canvas/1169-path-coordinates.html', page.with_suffix('.html'))
    shutil.copy2(ROOT / 'tests/canvas/1169-coordinate-lifetime.js', page.with_suffix('.js'))
    run(['bash', 'tools/watch/try.sh', page], env=env)
    ref, before, after = (answers(page.with_suffix('.' + s).read_text()) for s in ['chrome', 'main', 'lot'])
    assert len(ref) == 113 and set(ref) == set(before) == set(after)
    lost = [k for k in ref if before[k] == ref[k] and after[k] != ref[k]]
    wrong = [k for k in ref if after[k] != ref[k]]
    assert not lost and not wrong, (lost, wrong)
    print(f'lifetime: {len(ref)} readings, {sum(before[k] != v and after[k] == v for k, v in ref.items())} mended, 0 LOST, 0 wrong', flush=True)
    page = directory / 'retained-rect'
    shutil.copy2(ROOT / 'tests/canvas/1169-path-coordinates.html', page.with_suffix('.html'))
    shutil.copy2(ROOT / 'tests/canvas/1169-retained-rect-control.js', page.with_suffix('.js'))
    run(['bash', 'tools/watch/try.sh', page], env=env)
    ref, before, after = (answers(page.with_suffix('.' + s).read_text()) for s in ['chrome', 'main', 'lot'])
    assert len(ref) == 3 and before == after
    assert {k for k in ref if after[k] != ref[k]} == {'html saved rect path'}
    print('retained rect control: 3 readings, unchanged, 0 LOST, 1 baseline wrong (broader task stays open)', flush=True)
    env['NODE_PATH'] = str(ROOT / 'build/reference/node_modules')
    env['LD_LIBRARY_PATH'] = str(ROOT / 'build/reference/lib/lib') + ':' + env.get('LD_LIBRARY_PATH', '')
    for source in ['1169-path-pixels', '1154-path-pixels', '1139-line-dash-pixels', '1127-measure-pixels', '1019-textmetrics', '1117-gradient-pixels', '1108-pattern-pixels']:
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
        if source == '1169-path-pixels':
            assert mended == 32000, mended
            assert images['main'].crop((0, 0, 320, 20)).tobytes() == images['candidate'].crop((0, 0, 320, 20)).tobytes()
        else:
            assert before == after, source
        print(f'{source} actual PNG: 480000/480000 exact, {mended} mended, 0 LOST', flush=True)


if __name__ == '__main__':
    main()
