#!/usr/bin/env python3
"""CanvasGradient interface trial: Chromium, pinned main, candidate, actual PNGs.
PYTHONPATH=build/1037-python-deps python3 tests/canvas/check_1037.py --main build/1037-main --candidate build/litebird
Pillow==12.0.0 independently decodes RGB/RGBA PNGs. Numeric metric differences
already present in main are reported, not forgiven by changing expectations.
"""
import argparse
import os
from pathlib import Path
import subprocess

ROOT = Path(__file__).resolve().parents[2]


def run(command, **kwargs):
    return subprocess.run([str(x) for x in command], cwd=ROOT, capture_output=True,
                          text=True, check=True, timeout=240, **kwargs).stdout


def answers(text):
    return dict(line.split(' => ', 1) for line in text.splitlines() if ' => ' in line)


def score(reference, before, after, label):
    assert set(reference) == set(before) == set(after), label + ': missing answers'
    old = sum(before[k] == v for k, v in reference.items())
    new = sum(after[k] == v for k, v in reference.items())
    mended = sum(before[k] != v and after[k] == v for k, v in reference.items())
    lost = [k for k, v in reference.items() if before[k] == v and after[k] != v]
    print(f'{label}: main {old}/{len(reference)}, candidate {new}/{len(reference)}, mended {mended}, LOST {len(lost)}')
    assert not lost, lost
    assert mended > 0


def main():
    from PIL import Image
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--main', type=Path, required=True)
    parser.add_argument('--candidate', type=Path, required=True)
    args = parser.parse_args()
    directory = ROOT / 'build/1037-trial'
    directory.mkdir(parents=True, exist_ok=True)
    page = ROOT / 'tests/canvas/1037-gradient.html'
    script = ROOT / 'tests/canvas/1037-gradient.js'
    env = dict(os.environ, WATCH_SANDBOX=str(ROOT), WATCH_STATE=str(directory / 'watch'))
    browser = run(['bash', 'tools/watch/chrome.sh', page, script], env=env)
    (directory / 'browser.log').write_text(browser)
    reference = answers(browser)
    results = {}
    for label, binary in [('main', args.main.resolve()), ('candidate', args.candidate.resolve())]:
        text = run([binary, '--run-script', script, page])
        (directory / f'{label}.log').write_text(text)
        results[label] = answers(text)
        png = directory / f'{label}.png'
        png.unlink(missing_ok=True)
        run([binary, '--render-png', png, page])
    score(reference, results['main'], results['candidate'], 'scripts')
    numeric = [k for k in reference if ' numeric ' in k]
    assert numeric
    assert all(results['main'][k] == results['candidate'][k] for k in numeric)
    print(f'{len(numeric)} numeric answers unchanged from main')
    structural = [k for k in reference if k not in numeric]
    mismatches = [k for k in structural if results['candidate'][k] != reference[k]]
    for key in mismatches:
        print(f"MISMATCH {key}: browser {reference[key]!r}, candidate {results['candidate'][key]!r}")
    # Existing offscreen save/restore leaves an own colour property shadowing
    # the native restored paint. This interface change must neither hide nor
    # worsen it. Fail on any different exception, and require exact main parity.
    existing = ['offscreen '+kind+' restored identity' for kind in ['linear','radial','conic']]
    assert set(mismatches) == set(existing), mismatches
    assert all(results['main'][k] == results['candidate'][k] == 'false' for k in existing)
    print(f'{len(structural)-len(existing)}/{len(structural)} interface/argument/identity answers match Chromium; {len(existing)} pre-existing offscreen restored-identity differences unchanged')
    remaining = [k for k in numeric if results['candidate'][k] != reference[k]]
    (directory / 'existing-numeric-differences.txt').write_text('\n'.join(remaining) + '\n')
    print(f'{len(remaining)} numeric answers differ from Chromium, all pre-existing')
    env['NODE_PATH'] = str(ROOT / 'build/reference/node_modules')
    env['LD_LIBRARY_PATH'] = str(ROOT / 'build/reference/lib/lib') + ':' + env.get('LD_LIBRARY_PATH', '')
    print(run(['node', 'tests/canvas/1001-browser-pixels.cjs', page, directory / 'browser.png'], env=env).strip())
    images = {label: Image.open(directory / f'{label}.png').convert('RGBA') for label in ['browser', 'main', 'candidate']}
    samples = {}
    for label, image in images.items():
        assert image.size == (800, 600)
        samples[label] = {f'cell {cell}/{dx}/{dy}': image.getpixel(((cell % 10)*40+dx, (cell//10)*40+dy))
                          for cell in range(20) for dx in [5,20,35] for dy in [5,20,35]}
    assert all(pixel == (0,204,102,255) for pixel in samples['browser'].values())
    score(samples['browser'], samples['main'], samples['candidate'], 'actual PNG samples')
    for label, image in images.items():
        for x in [20,140,260]:
            assert image.getpixel((x,100)) == (0,204,102,255), label+' opaque gradient paint'
    # Cell19 asks the pre-existing offscreen restored-identity question too.
    # Keep it visibly red, pin the exact region/colours and require full browser
    # equality everywhere else, rather than dropping or blessing arbitrary ink.
    browser, candidate, before = (images[k] for k in ['browser','candidate','main'])
    differences = 0
    for y in range(600):
        for x in range(800):
            if browser.getpixel((x,y)) == candidate.getpixel((x,y)):
                continue
            assert 360 <= x < 400 and 40 <= y < 80, (x,y)
            assert browser.getpixel((x,y)) == (0,204,102,255)
            assert candidate.getpixel((x,y)) == before.getpixel((x,y)) == (255,0,0,255)
            differences += 1
    assert differences == 1600
    print('full PNG: browser equality except exactly 1600 unchanged red pixels in the existing offscreen restore cell')


if __name__ == '__main__':
    main()
