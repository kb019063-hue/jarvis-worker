#!/usr/bin/env python3
"""Compare the Chromium canvas control with unhinted FreeType; exits 1 if unequal.

Usage: glyph_chromium_compare.py FONT.ttf SCREENSHOT.png
The fixed control is black H at alphabetic baseline (10,40), 13px, on white.
Any non-grayscale/transparent pixel or unexpected size is an error, not ignored.
"""
import argparse
import json
from PIL import Image
import freetype
from glyph_coverage_oracle import compare, reference


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('font')
    p.add_argument('image')
    args = p.parse_args()
    with Image.open(args.image) as source:
        image = source.convert('RGBA')
    if image.size != (100, 100):
        p.error('expected 100 by 100 image')
    actual = {}
    for y in range(100):
        for x in range(100):
            r, g, b, a = image.getpixel((x, y))
            if r != g or g != b or a != 255:
                p.error('expected opaque grayscale pixels')
            if r != 255:
                actual[(x - 10, y - 40)] = 255 - r
    face = freetype.Face(args.font)
    glyph, ref = reference(face, ord('H'), 13)
    result = {'glyph': glyph, 'freetype_version': freetype.version(), **compare(ref, actual)}
    print(json.dumps(result, indent=2))
    return int(result['different'] != 0)


if __name__ == '__main__':
    raise SystemExit(main())
