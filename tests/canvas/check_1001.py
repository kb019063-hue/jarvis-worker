#!/usr/bin/env python3
"""Independent script and real-PNG trial for Phase 1001.

python3 tests/canvas/check_1001.py --main build/1001-main --candidate build/litebird
The pinned browser is installed by tools/watch/chrome.sh; PNGs use Pillow's
independent RGB/RGBA decoder. No assertions are inferred from getImageData.
"""
import argparse
import os
from pathlib import Path
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'tools/conformance'))


def run(command, **kwargs):
    return subprocess.run([str(x) for x in command], check=True, capture_output=True,
                          text=True, timeout=240, cwd=ROOT, **kwargs).stdout


def answers(text):
    return dict(line.split(' => ', 1) for line in text.splitlines() if ' => ' in line)


def score(reference, before, after, label):
    if set(reference) != set(before) or set(reference) != set(after):
        raise AssertionError(f'{label}: missing or unexpected questions')
    right_before = right_after = mended = lost = 0
    for question, expected in reference.items():
        was, now = before[question] == expected, after[question] == expected
        right_before += was
        right_after += now
        mended += now and not was
        lost += was and not now
        if not now:
            print(f'{label} mismatch {question}: expected={expected!r} before={before[question]!r} after={after[question]!r}')
    print(f'{label}: main {right_before}/{len(reference)}, candidate {right_after}/{len(reference)}, mended {mended}, LOST {lost}')
    assert lost == 0 and right_after == len(reference)
    assert mended > 0


def main():
    from PIL import Image
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--main', required=True, type=Path)
    p.add_argument('--candidate', required=True, type=Path)
    args = p.parse_args()
    out = ROOT / 'build/1001-trial'
    out.mkdir(parents=True, exist_ok=True)
    page = ROOT / 'tests/canvas/1001-canvas-owner.html'
    script = ROOT / 'tests/canvas/1001-canvas-owner.js'
    env = dict(os.environ, WATCH_SANDBOX=str(ROOT), WATCH_STATE=str(out / 'watch'))
    chrome = run(['bash', 'tools/watch/chrome.sh', page, script], env=env)
    (out / 'browser.log').write_text(chrome)
    results = {}
    for label, binary in [('main', args.main.resolve()), ('candidate', args.candidate.resolve())]:
        text = run([binary, '--run-script', script, page])
        (out / f'{label}.log').write_text(text)
        results[label] = answers(text)
        png = out / f'{label}.png'
        png.unlink(missing_ok=True)
        run([binary, '--viewport=240x120', '--render-png', png, page])
    score(answers(chrome), results['main'], results['candidate'], 'scripts')
    env['NODE_PATH'] = str(ROOT / 'build/reference/node_modules')
    env['LD_LIBRARY_PATH'] = str(ROOT / 'build/reference/lib/lib') + ':' + env.get('LD_LIBRARY_PATH', '')
    print(run(['node', 'tests/canvas/1001-browser-pixels.cjs', page, out / 'browser.png'], env=env).strip())
    images = {label: Image.open(out / f'{label}.png').convert('RGBA')
              for label in ['browser', 'main', 'candidate']}
    # Read actual file pixels at nine interior locations in every cell. No
    # layout/paint dump, API readback or page assertion supplies these colours.
    sampled = {}
    for label, image in images.items():
        assert image.size == (240, 120)
        sampled[label] = {f'cell {cell} offset {dx},{dy}': image.getpixel(((cell % 6)*40+dx, (cell//6)*60+dy))
                          for cell in range(12) for dx in [5,20,35] for dy in [5,30,55]}
    assert all(pixel == (0, 204, 102, 255) for pixel in sampled['browser'].values())
    score(sampled['browser'], sampled['main'], sampled['candidate'], 'actual PNG samples')
    print('candidate/browser full PNG equality:', images['candidate'].tobytes() == images['browser'].tobytes())
    assert images['candidate'].tobytes() == images['browser'].tobytes()
    return 0


if __name__ == '__main__':
    raise SystemExit(main())
