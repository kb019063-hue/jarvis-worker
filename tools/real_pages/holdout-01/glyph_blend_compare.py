#!/usr/bin/env python3
"""Compare Chromium glyph color tiles to exact FreeType-mask compositing.

The model is BitmapRenderer's opaque-destination text path, not its glyph
rasterizer. Exit 1 on any RGBA byte difference; 2 on malformed inputs.
"""
import argparse
import hashlib
import json
from pathlib import Path

import freetype
from PIL import Image
from glyph_coverage_oracle import reference

CHARS = 'UpdateCnclofirm'
PAIRS = [((255, 255, 255), (0, 0, 0), 255),
         ((239, 239, 239), (0, 0, 0), 255),
         ((49, 95, 162), (212, 41, 83), 255),
         ((239, 239, 239), (0, 0, 0), 128)]
FONT_HASH = 'abdc775b21b1bc470d50c97e790d276f2054b7504e56e5bd3e64f48d68582322'


def blend(background, foreground, alpha, coverage):
    a = (alpha * coverage + 127) // 255
    return tuple((s * a + d * (255 - a) + 127) // 255
                 for d, s in zip(background, foreground)) + (255,)


def compare(face, image):
    if image.size != (576, 240):
        raise ValueError('expected 576 by 240 image')
    image = image.convert('RGBA')
    rows = []
    for ci, ch in enumerate(CHARS):
        _, mask = reference(face, ord(ch), 13)
        if any(not (-8 <= x < 40 and -32 <= y < 16) for x, y in mask):
            raise ValueError('FreeType glyph exceeds its tile')
        for pi, (bg, fg, alpha) in enumerate(PAIRS):
            i = ci * len(PAIRS) + pi
            left, top = (i % 12) * 48, (i // 12) * 48
            differing = channels = max_delta = 0
            for y in range(48):
                for x in range(48):
                    cov = mask.get((x - 8, y - 32), 0)
                    expected = blend(bg, fg, alpha, cov)
                    actual = image.getpixel((left + x, top + y))
                    delta = [abs(a - b) for a, b in zip(actual, expected)]
                    differing += any(delta)
                    channels += sum(d != 0 for d in delta)
                    max_delta = max(max_delta, *delta)
            rows.append({'char': ch, 'pair': pi, 'different_pixels': differing,
                         'different_channels': channels, 'max_delta': max_delta})
    return rows


def check_browser(data):
    if not isinstance(data, dict) or data.get('version') != 'HeadlessChrome/131.0.6778.0':
        raise ValueError('unexpected browser version')
    fonts = data.get('span_fonts')
    if not isinstance(fonts, list) or not any(isinstance(f, dict) and f.get('isCustomFont') is True and
                                               f.get('postScriptName') == 'DejaVuSans' for f in fonts):
        raise ValueError('companion span did not use embedded DejaVu Sans')


def check_engine(data):
    if not isinstance(data, list) or len(data) != len(PAIRS):
        raise ValueError('expected four engine rows')
    differences = 0
    for row, (bg, fg, alpha) in zip(data, PAIRS):
        if not isinstance(row, list) or len(row) != 256:
            raise ValueError('expected 256 engine samples per row')
        for cov, rgba in enumerate(row):
            if not isinstance(rgba, list) or len(rgba) != 4 or any(type(x) is not int or not 0 <= x <= 255 for x in rgba):
                raise ValueError('invalid engine RGBA sample')
            differences += tuple(rgba) != blend(bg, fg, alpha, cov)
    return differences


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('font', type=Path)
    p.add_argument('image', type=Path)
    p.add_argument('--engine', type=Path, required=True, help='JSON emitted by glyph_blend_engine')
    p.add_argument('--browser', type=Path, required=True, help='JSON emitted by glyph_blend_reference.cjs')
    a = p.parse_args()
    try:
        if hashlib.sha256(a.font.read_bytes()).hexdigest() != FONT_HASH:
            raise ValueError('unexpected font bytes')
        check_browser(json.loads(a.browser.read_text()))
        face = freetype.Face(str(a.font))
        with Image.open(a.image) as image:
            rows = compare(face, image)
        engine_differences = check_engine(json.loads(a.engine.read_text()))
        print(json.dumps({'freetype_version': freetype.version(), 'engine_samples_different': engine_differences,
                          'cases': rows}, indent=2))
        return int(engine_differences != 0 or any(r['different_pixels'] for r in rows))
    except (OSError, ValueError, freetype.FT_Exception) as error:
        p.exit(2, f'error: {error}\n')


if __name__ == '__main__':
    raise SystemExit(main())
