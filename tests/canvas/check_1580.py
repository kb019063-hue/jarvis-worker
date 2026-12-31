#!/usr/bin/env python3
"""Shared lineCap/lineJoin/miterLimit accessors plus historic browser and native pixel controls.

PYTHONPATH=build/python python3 tests/canvas/check_1580.py --main PATH --candidate build/litebird
Install Pillow in build/python; tools/watch/chrome.sh installs Chromium.
"""
import argparse
import os
from pathlib import Path
import shutil
import subprocess

ROOT = Path(__file__).resolve().parents[2]


def run(command, env):
    p = subprocess.run([str(x) for x in command], cwd=ROOT, env=env,
                       text=True, capture_output=True, timeout=240)
    assert p.returncode == 0, (command, p.stdout, p.stderr)
    assert 'callbacks still due' not in p.stderr and 'time limit' not in p.stderr, p.stderr
    return p.stdout


def answers(path):
    rows = [line.split(' => ', 1) for line in path.read_text().splitlines() if ' => ' in line]
    assert rows and len(rows) == len(dict(rows)), path
    return dict(rows)


def main():
    from PIL import Image
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--main', type=Path, required=True)
    parser.add_argument('--candidate', type=Path, required=True)
    args = parser.parse_args()
    directory = ROOT / 'build/1580-trial'
    (directory / 'watch/pm').mkdir(parents=True, exist_ok=True)
    base = directory / 'watch/pm/litebird'
    base.unlink(missing_ok=True)
    base.symlink_to(args.main.resolve())
    env = dict(os.environ, WATCH_SANDBOX=str(ROOT), WATCH_STATE=str(directory / 'watch'),
               TRY_LOT=str(args.candidate.resolve()), NODE_PATH=str(ROOT / 'build/reference/node_modules'),
               LD_LIBRARY_PATH=str(ROOT / 'build/reference/lib/lib') + ':' + os.environ.get('LD_LIBRARY_PATH', ''))
    fixtures = [
        ('line-cap-join-miter', '1580-line-cap-join-miter', '1580-line-cap-join-miter', 386, True),
        ('save-restore', '1526-save-restore', '1526-save-restore', 99, True),
        ('direction', '1456-direction', '1456-direction', 160, True),
        ('alpha', '1424-global-alpha', '1424-global-alpha', 164, True),
        ('reset', '1401-canvas-reset', '1401-canvas-reset', 78, True),
        ('offset', '1359-line-dash-offset', '1359-line-dash-offset', 153, True),
        ('setlinedash', '1345-set-line-dash', '1345-set-line-dash', 270, True),
        ('ellipse', '1300-retained-ellipse', '1300-retained-ellipse', 238, True),
        ('arcto', '1282-retained-arcto', '1282-retained-arcto', 160, True),
        ('arc', '1272-retained-arc', '1272-retained-arc', 172, True),
        ('new-other-paths', '1272-other-path-control', '1272-other-path-control', 7, False),
        ('quadratic', '1258-retained-quadratic', '1258-retained-quadratic', 92, True),
        ('rect', '1251-retained-rect', '1251-retained-rect', 75, True),
        ('bezier', '1251-retained-bezier', '1251-retained-bezier', 57, True),
        ('other-paths', '1251-other-path-control', '1251-other-path-control', 5, False),
        ('removed-frame', '1169-path-coordinates', '1169-removed-frame', 17, True),
        ('coordinates', '1169-path-coordinates', '1169-path-coordinates', 269, True),
        ('lifetime', '1169-path-coordinates', '1169-coordinate-lifetime', 113, True),
        ('old-rect', '1169-path-coordinates', '1169-retained-rect-control', 3, True),
        ('boundaries', '1154-path-boundaries', '1154-path-boundaries', 143, False),
        ('dash', '1139-line-dash', '1139-line-dash', 143, False),
        ('measure', '1127-measure-text', '1127-measure-text', 151, False),
        ('metrics', '1019-textmetrics', '1019-textmetrics', 634, False),
        ('gradients', '1117-gradient-factories', '1117-gradient-factories', 929, False),
        ('patterns', '1108-pattern-factories', '1108-pattern-factories', 110, False),
    ]
    for label, html, script, count, exact in fixtures:
        page = directory / label
        shutil.copy2(ROOT / f'tests/canvas/{html}.html', page.with_suffix('.html'))
        shutil.copy2(ROOT / f'tests/canvas/{script}.js', page.with_suffix('.js'))
        run(['bash', 'tools/watch/try.sh', page], env)
        ref, before, after = (answers(page.with_suffix('.' + s)) for s in ['chrome', 'main', 'lot'])
        assert len(ref) == count and set(ref) == set(before) == set(after), label
        lost = [k for k in ref if before[k] == ref[k] and after[k] != ref[k]]
        mended = sum(before[k] != ref[k] and after[k] == ref[k] for k in ref)
        wrong = [k for k in ref if after[k] != ref[k]]
        print(f'{label}: {count} readings, {mended} mended, {len(lost)} LOST, {len(wrong)} wrong', flush=True)
        assert not lost and (not exact or not wrong), (label, lost, wrong)
        if label == 'other-paths':
            assert not wrong
        if label == 'new-other-paths':
            assert not wrong
        if label == 'dash':
            assert not wrong, wrong
            assert after['off snapshot survives reset'] == ref['off snapshot survives reset']
            assert after['html numeric 11'] == ref['html numeric 11'] == '3.4028234663852886e+38,2'
            assert after['off numeric 11'] == ref['off numeric 11'] == '3.4028234663852886e+38,2'
    nav = run(['node', 'tests/canvas/1580-navigation.cjs'], env)
    expected = ['html navigation => square;bevel;4;1;miter', 'off navigation => square;bevel;4;1;miter']
    assert nav.splitlines() == expected, nav
    print('browser navigation: saved and local setters both apply after frame removal on both interfaces', flush=True)
    for name in ['1580-line-cap-join-miter-pixels', '1526-save-restore-pixels', '1456-direction-pixels', '1424-global-alpha-pixels', '1401-canvas-reset-pixels', '1359-line-dash-offset-pixels', '1345-set-line-dash-pixels', '1318-native-pixels', '1169-path-pixels']:
        page = ROOT / f'tests/canvas/{name}.html'
        for label, binary in [('main', args.main.resolve()), ('candidate', args.candidate.resolve())]:
            run([binary, '--render-png', directory / f'{name}-{label}.png', page], env)
        run(['node', 'tests/canvas/1001-browser-pixels.cjs', page, directory / f'{name}-browser.png'], env)
        images = [Image.open(directory / f'{name}-{label}.png').convert('RGBA') for label in ['main', 'candidate', 'browser']]
        assert all(i.size == (800, 600) for i in images)
        before, after, ref = [list(i.getdata()) for i in images]
        lost = sum(a == c and b != c for a, b, c in zip(before, after, ref))
        wrong = sum(b != c for b, c in zip(after, ref))
        changed = sum(a != b for a, b in zip(before, after))
        wrong_changed = sum(a != b and b != c for a, b, c in zip(before, after, ref))
        print(f'{name}: 480000 pixels, {wrong} browser differences, {changed} changed, {lost} LOST', flush=True)
        assert not lost and not wrong_changed
        if name not in ('1401-canvas-reset-pixels', '1424-global-alpha-pixels', '1456-direction-pixels', '1526-save-restore-pixels', '1580-line-cap-join-miter-pixels'):
            assert not changed
        if name in ('1401-canvas-reset-pixels', '1424-global-alpha-pixels', '1169-path-pixels', '1456-direction-pixels', '1484-font-pixels', '1580-line-cap-join-miter-pixels'):
            assert not wrong


if __name__ == '__main__':
    main()
