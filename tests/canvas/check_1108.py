#!/usr/bin/env python3
"""Browser/main/candidate factory answers and exact actual-PNG comparison.
Requires Pillow (and the browser dependencies installed by tools/watch/chrome.sh).
python3 tests/canvas/check_1108.py --main build/1108-main/litebird --candidate build/litebird
"""
import argparse
import os
from pathlib import Path
import subprocess

ROOT = Path(__file__).resolve().parents[2]


def run(command, **kwargs):
    p = subprocess.run([str(x) for x in command], cwd=ROOT, capture_output=True,
                       text=True, timeout=180, **kwargs)
    assert p.returncode == 0, (command, p.stdout, p.stderr)
    assert 'time limit' not in p.stderr.lower(), p.stderr
    return p.stdout


def main():
    from PIL import Image
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--main', type=Path, required=True)
    parser.add_argument('--candidate', type=Path, required=True)
    args = parser.parse_args()
    directory = ROOT / 'build/1108-trial'
    (directory / 'watch/pm').mkdir(parents=True, exist_ok=True)
    baseline = directory / 'watch/pm/litebird'
    baseline.unlink(missing_ok=True)
    baseline.symlink_to(args.main.resolve())
    page = directory / 'factories.html'
    page.write_text((ROOT / 'tests/canvas/1108-pattern-factories.html').read_text())
    page.with_suffix('.js').write_text((ROOT / 'tests/canvas/1108-pattern-factories.js').read_text())
    env = dict(os.environ, WATCH_SANDBOX=str(ROOT), WATCH_STATE=str(directory / 'watch'),
               TRY_LOT=str(args.candidate.resolve()))
    print(run(['bash', 'tools/watch/try.sh', page.with_suffix('')], env=env).strip())
    expected = page.with_suffix('.chrome').read_text()
    assert len(expected.splitlines()) == 110
    assert page.with_suffix('.lot').read_text() == expected
    pixels_page = ROOT / 'tests/canvas/1108-pattern-pixels.html'
    for label, binary in [('main', args.main.resolve()), ('candidate', args.candidate.resolve())]:
        run([binary, '--render-png', directory / f'{label}.png', pixels_page])
    env['NODE_PATH'] = str(ROOT / 'build/reference/node_modules')
    env['LD_LIBRARY_PATH'] = str(ROOT / 'build/reference/lib/lib') + ':' + env.get('LD_LIBRARY_PATH', '')
    print(run(['node', 'tests/canvas/1001-browser-pixels.cjs', pixels_page, directory / 'browser.png'], env=env).strip())
    images = {label: Image.open(directory / f'{label}.png').convert('RGBA')
              for label in ['main', 'candidate', 'browser']}
    assert all(image.size == (800, 600) for image in images.values())
    pixels = {label: list(image.getdata()) for label, image in images.items()}
    before, after, reference = (pixels[label] for label in ['main', 'candidate', 'browser'])
    mended = sum(a != r and b == r for a, b, r in zip(before, after, reference))
    lost = sum(a == r and b != r for a, b, r in zip(before, after, reference))
    print(f'actual PNG: {len(reference)} pixels, {mended} mended, {lost} LOST')
    assert after == reference
    assert mended == 2048 and lost == 0
    assert images['main'].crop((0, 0, 64, 32)).tobytes() == images['candidate'].crop((0, 0, 64, 32)).tobytes()
    print('Both pre-existing 32x32 control bands unchanged')


if __name__ == '__main__':
    main()
