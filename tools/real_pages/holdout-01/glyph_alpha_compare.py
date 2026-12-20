#!/usr/bin/env python3
"""Compare alpha arithmetic hypotheses with pinned Chromium glyph tiles.

These are diagnostic models, not proposed engine implementations. Every RGBA
pixel is compared at zero tolerance; exit 1 when any model differs, 2 on
invalid input. FreeType coverage and font/browser are independently pinned.
"""
import argparse
import hashlib
import json
from pathlib import Path
import freetype
from PIL import Image
from glyph_blend_compare import blend, check_browser, FONT_HASH
from glyph_coverage_oracle import reference

CHARS = 'UpdateCnclofirm'
GREY = (239, 239, 239)
BLUE = (49, 95, 162)
RED = (212, 41, 83)
BLACK = (0, 0, 0)
# CSS alpha expressed exactly as rational, and the engine's nearest byte.
PAIRS = [(GREY, BLACK, 1, 1, 255), (GREY, BLACK, 1, 4, 64),
         (GREY, BLACK, 1, 2, 128), (GREY, BLACK, 3, 4, 191),
         (BLUE, RED, 1, 1, 255), (BLUE, RED, 1, 4, 64),
         (BLUE, RED, 1, 2, 128), (BLUE, RED, 3, 4, 191)]
MODELS = ('engine', 'single_byte', 'single_css')


def expected(model, background, foreground, num, den, alpha, coverage):
    if model == 'engine':
        return blend(background, foreground, alpha, coverage)
    if model == 'single_byte':
        num, den = alpha, 255
    elif model != 'single_css':
        raise ValueError('unknown model')
    divisor = den * 255
    weight = num * coverage
    return tuple((dst * (divisor - weight) + src * weight + divisor // 2) // divisor
                 for dst, src in zip(background, foreground)) + (255,)


def compare(face, image):
    if image.size != (576, 480):
        raise ValueError('expected a 576 by 480 image')
    image = image.convert('RGBA')
    result = []
    for ci, ch in enumerate(CHARS):
        _, mask = reference(face, ord(ch), 13)
        if any(not (-8 <= x < 40 and -32 <= y < 16) for x, y in mask):
            raise ValueError('FreeType glyph exceeds tile')
        for pi, pair in enumerate(PAIRS):
            i = ci * len(PAIRS) + pi
            left, top = i % 12 * 48, i // 12 * 48
            counts = {name: {'different_pixels': 0, 'different_channels': 0,
                             'max_delta': 0, 'mended': 0, 'lost': 0} for name in MODELS}
            for y in range(48):
                for x in range(48):
                    cov = mask.get((x - 8, y - 32), 0)
                    actual = image.getpixel((left + x, top + y))
                    baseline = expected('engine', *pair, cov)
                    for name, stats in counts.items():
                        predicted = expected(name, *pair, cov)
                        delta = [abs(a - b) for a, b in zip(actual, predicted)]
                        stats['different_pixels'] += any(delta)
                        stats['different_channels'] += sum(d != 0 for d in delta)
                        stats['max_delta'] = max(stats['max_delta'], *delta)
                        stats['mended'] += baseline != actual and predicted == actual
                        stats['lost'] += baseline == actual and predicted != actual
            result.append({'char': ch, 'pair': pi, 'models': counts})
    return result


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('font', type=Path)
    p.add_argument('image', type=Path)
    p.add_argument('--browser', type=Path, required=True)
    args = p.parse_args()
    try:
        if hashlib.sha256(args.font.read_bytes()).hexdigest() != FONT_HASH:
            raise ValueError('unexpected font bytes')
        check_browser(json.loads(args.browser.read_text()))
        face = freetype.Face(str(args.font))
        with Image.open(args.image) as image:
            rows = compare(face, image)
        print(json.dumps({'freetype_version': freetype.version(), 'cases': rows}, indent=2))
        return int(any(m['different_pixels'] for r in rows for m in r['models'].values()))
    except (OSError, ValueError, freetype.FT_Exception) as error:
        p.exit(2, f'error: {error}\n')


if __name__ == '__main__':
    raise SystemExit(main())
