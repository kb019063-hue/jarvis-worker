#!/usr/bin/env python3
"""Report exact RGBA differences and optional overlapping reference rectangles.

Usage: pixel_diagnostic.py REFERENCE.png ACTUAL.png [--regions regions.json]
regions.json is an object mapping names to [left, top, right, bottom] in
reference pixel coordinates. Rectangles are half-open, clipped to the image;
counts overlap when rectangles overlap. The outside-union count is independent.
Pillow is needed (e.g. python3 -m pip install --target build/python-deps Pillow).
"""
import argparse
import json
import math
from pathlib import Path

from PIL import Image


def compare(reference, actual, regions):
    with Image.open(reference) as img:
        ref = img.convert('RGBA')
    with Image.open(actual) as img:
        got = img.convert('RGBA')
    if ref.size != got.size:
        raise ValueError(f'image dimensions differ: {ref.size} vs {got.size}')
    width, height = ref.size
    boxes = {}
    for name, rect in regions.items():
        if not isinstance(name, str) or not isinstance(rect, list) or len(rect) != 4:
            raise ValueError('regions must map names to four numbers')
        if any(isinstance(v, bool) or not isinstance(v, (int, float)) or not math.isfinite(v) for v in rect):
            raise ValueError(f'invalid rectangle {name!r}')
        left, top, right, bottom = rect
        if right < left or bottom < top:
            raise ValueError(f'inverted rectangle {name!r}')
        l = max(0, min(width, math.floor(left)))
        t = max(0, min(height, math.floor(top)))
        r = l if right == left else max(0, min(width, math.ceil(right)))
        d = t if bottom == top else max(0, min(height, math.ceil(bottom)))
        boxes[name] = (l, t, r, d)
    a, b = ref.tobytes(), got.tobytes()
    count, outside = 0, 0
    channel = [0, 0, 0, 0]
    counts = dict.fromkeys(boxes, 0)
    minx, miny, maxx, maxy = width, height, -1, -1
    for i in range(width * height):
        j = i * 4
        if a[j:j+4] == b[j:j+4]:
            continue
        count += 1
        x, y = i % width, i // width
        minx, miny, maxx, maxy = min(minx, x), min(miny, y), max(maxx, x), max(maxy, y)
        for c in range(4):
            channel[c] += a[j+c] != b[j+c]
        inside = False
        for name, (l, t, r, d) in boxes.items():
            if l <= x < r and t <= y < d:
                counts[name] += 1
                inside = True
        outside += not inside
    return {'size': [width, height], 'different_pixels': count,
            'bounding_box': [minx, miny, maxx+1, maxy+1] if count else None,
            'different_channels': dict(zip(('r', 'g', 'b', 'a'), channel)),
            'regions': {name: {'box': list(boxes[name]), 'different_pixels': counts[name]} for name in boxes},
            'outside_region_union': outside}


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('reference', type=Path)
    p.add_argument('actual', type=Path)
    p.add_argument('--regions', type=Path)
    args = p.parse_args()
    regions = json.loads(args.regions.read_text()) if args.regions else {}
    if not isinstance(regions, dict):
        p.error('regions must be a JSON object')
    try:
        print(json.dumps(compare(args.reference, args.actual, regions), indent=2))
    except (ValueError, OSError) as e:
        p.exit(2, f'{e}\n')

if __name__ == '__main__':
    main()
