#!/usr/bin/env python3
"""Check same-engine label crops, relative to each paragraph, at exact RGBA.

This is an independent paint cross-check of the geometry probe; it does not
compare to Chromium and cannot establish full-page parity.
"""
import argparse
import re
import subprocess
import tempfile
from pathlib import Path
from PIL import Image

HERE = Path(__file__).resolve().parent
PAGE = HERE / 'select_baseline_probe.html'
ROWS = ('blank-control', 'blank-marker', 'text-control', 'text-marker',
        'filled-control', 'filled-marker')
BOX = re.compile(r'^\s*BlockBox #([\w-]+) \[x=([-\d.]+) y=([-\d.]+) w=([-\d.]+) h=([-\d.]+)\]')


def parse_boxes(dump):
    boxes = {}
    for line in dump.splitlines():
        match = BOX.match(line)
        if match and match[1] in ROWS:
            if match[1] in boxes:
                raise ValueError('duplicate paragraph ' + match[1])
            boxes[match[1]] = tuple(float(x) for x in match.groups()[1:])
    if set(boxes) != set(ROWS):
        raise ValueError('missing paragraphs: ' + ', '.join(sorted(set(ROWS) - set(boxes))))
    return boxes


def compare(image, boxes):
    if image.size != (800, 600):
        raise ValueError(f'unexpected viewport: {image.size}')
    image = image.convert('RGBA')
    crops = {}
    for row in ROWS:
        x, y, w, h = boxes[row]
        if not x.is_integer() or not y.is_integer() or w < 129 or h < 19:
            raise ValueError(f'unsupported paragraph geometry for {row}: {boxes[row]}')
        x, y = int(x), int(y)
        if x < 0 or y < 0 or x + 129 > image.width or y + 19 > image.height:
            raise ValueError(f'crop outside viewport: {row}')
        # The 129x19 crop ends before the select and includes the full label.
        raw = image.crop((x, y, x + 129, y + 19)).tobytes()
        crops[row] = [raw[i:i + 4] for i in range(0, len(raw), 4)]
        if not any(px[:3] != b'\xff\xff\xff' for px in crops[row]):
            raise ValueError(f'empty label crop: {row}')
    ref = crops['text-control']
    return {row: sum(a != b for a, b in zip(ref, crop)) for row, crop in crops.items()}


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('binary', help='Litebird executable')
    args = p.parse_args()
    try:
        dump = subprocess.run([args.binary, '--dump-layout', str(PAGE)], check=True,
                              capture_output=True, text=True, timeout=60).stdout
        with tempfile.TemporaryDirectory() as temp:
            png = Path(temp) / 'paint.png'
            subprocess.run([args.binary, '--render-png', str(png), str(PAGE)], check=True,
                           capture_output=True, text=True, timeout=60)
            with Image.open(png) as image:
                differences = compare(image, parse_boxes(dump))
        for name, count in differences.items():
            print(f'{name}: {count} differing RGBA pixels vs text-control')
        return int(any(differences.values()))
    except (OSError, ValueError, subprocess.SubprocessError) as exc:
        p.exit(2, f'invalid paint check: {exc}\n')


if __name__ == '__main__':
    raise SystemExit(main())
