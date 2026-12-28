#!/usr/bin/env python3
"""Independent restored-paint trial; requires Pillow and the reference browser.
python3 tests/canvas/check_1054.py --main build/1054-main --candidate build/litebird
All comparisons are exact; existing browser differences are reported, not waived
by a tolerance. tools/watch/try.sh independently prints mended and LOST lines.
"""
import argparse
import os
from pathlib import Path
import subprocess

ROOT = Path(__file__).resolve().parents[2]


def run(command, **kwargs):
    proc = subprocess.run([str(x) for x in command], cwd=ROOT, capture_output=True,
                          text=True, timeout=240, **kwargs)
    assert proc.returncode == 0, (command, proc.stdout, proc.stderr)
    assert 'time limit' not in proc.stderr.lower(), proc.stderr
    return proc.stdout


def score(reference, before, after, label, require_mended=True):
    assert set(reference) == set(before) == set(after), label + ': missing answers'
    old = sum(before[k] == v for k, v in reference.items())
    new = sum(after[k] == v for k, v in reference.items())
    mended = sum(before[k] != v and after[k] == v for k, v in reference.items())
    lost = [k for k, v in reference.items() if before[k] == v and after[k] != v]
    print(f'{label}: main {old}/{len(reference)}, candidate {new}/{len(reference)}, mended {mended}, LOST {len(lost)}')
    assert not lost, lost[:30]
    if require_mended:
        assert mended > 0


def main():
    from PIL import Image
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--main', type=Path, required=True)
    parser.add_argument('--candidate', type=Path, required=True)
    args = parser.parse_args()
    directory = ROOT / 'build/1054-trial'
    (directory / 'watch/pm').mkdir(parents=True, exist_ok=True)
    baseline = directory / 'watch/pm/litebird'
    baseline.unlink(missing_ok=True)
    baseline.symlink_to(args.main.resolve())
    page = directory / 'paint.html'
    page.write_text((ROOT / 'tests/canvas/1054-html-restore.html').read_text())
    page.with_suffix('.js').write_text((ROOT / 'tests/canvas/1054-html-restore.js').read_text())
    env = dict(os.environ, WATCH_SANDBOX=str(ROOT), WATCH_STATE=str(directory / 'watch'),
               TRY_LOT=str(args.candidate.resolve()))
    print(run(['bash', 'tools/watch/try.sh', page.with_suffix('')], env=env))
    answers = {}
    for label, suffix in [('browser', 'chrome'), ('main', 'main'), ('candidate', 'lot')]:
        text = page.with_suffix('.' + suffix).read_text()
        answers[label] = dict(line.split(' => ', 1) for line in text.splitlines() if ' => ' in line)
        assert answers[label].get('the end') == 'reached', (label, 'incomplete script')
        (directory / f'{label}.log').write_text(text)
    score(answers['browser'], answers['main'], answers['candidate'], 'scripts')
    for label, binary in [('main', args.main.resolve()), ('candidate', args.candidate.resolve())]:
        png = directory / f'{label}.png'
        png.unlink(missing_ok=True)
        run([binary, '--render-png', png, page])
    env['NODE_PATH'] = str(ROOT / 'build/reference/node_modules')
    env['LD_LIBRARY_PATH'] = str(ROOT / 'build/reference/lib/lib') + ':' + env.get('LD_LIBRARY_PATH', '')
    print(run(['node', 'tests/canvas/1001-browser-pixels.cjs', page, directory / 'browser.png'], env=env).strip())
    images = {label: Image.open(directory / f'{label}.png').convert('RGBA') for label in answers}
    assert all(image.size == (800, 600) for image in images.values())
    # Every pixel, not a successful script readback or a hand-picked sample.
    pixels = {label: dict(enumerate(image.getdata())) for label, image in images.items()}
    # The claim-base binary already contains Phase 1054's pixel repair. This
    # row must preserve those pixels, not require the same improvement twice.
    score(pixels['browser'], pixels['main'], pixels['candidate'], 'actual PNG pixels',
          require_mended=False)
    for label in images:
        # The bottom native-paint rows and alpha controls must remain exactly main.
        assert images[label].crop((0, 64, 256, 128)).tobytes() == images['main'].crop((0, 64, 256, 128)).tobytes(), label
    print('Opaque native paint and neighbour rows unchanged from main')


if __name__ == '__main__':
    main()
