#!/usr/bin/env python3
"""Compare actual Litebird glyph masks to unhinted FreeType, in baseline coordinates.

Usage: PYTHONPATH=build/python-deps python3 glyph_coverage_oracle.py FONT.ttf ENGINE.json
The JSON is emitted by glyph_coverage_probe. This measures integer sizes at
integer origin only; it does not imply Chromium or fractional-size parity.
Exit 1 on any differing byte, 2 on malformed input or oracle failure.
"""
import argparse
import json
import sys
from pathlib import Path
import freetype


def pixels(x, y, width, height, coverage):
    if any(type(v) is not int for v in (x, y, width, height)):
        raise ValueError('bitmap coordinates and dimensions must be integers')
    if width < 0 or height < 0 or len(coverage) != width * height:
        raise ValueError('invalid bitmap dimensions')
    if any(type(v) is not int or not 0 <= v <= 255 for v in coverage):
        raise ValueError('coverage outside byte range')
    return {(x + i % width, y + i // width): v for i, v in enumerate(coverage) if v}


def compare(a, b):
    keys = a.keys() | b.keys()
    deltas = [abs(a.get(p, 0) - b.get(p, 0)) for p in keys]
    return {'ink': len(keys), 'different': sum(d != 0 for d in deltas),
            'at_least_2': sum(d >= 2 for d in deltas),
            'at_least_4': sum(d >= 4 for d in deltas), 'max_delta': max(deltas, default=0)}


def reference(face, codepoint, size):
    if type(codepoint) is not int or not 0 <= codepoint <= 0x10FFFF or 0xD800 <= codepoint <= 0xDFFF:
        raise ValueError('codepoint must be a Unicode scalar integer')
    face.set_char_size(size * 64)
    gid = face.get_char_index(codepoint)
    if not gid:
        raise ValueError(f'missing reference glyph U+{codepoint:04X}')
    face.load_glyph(gid, freetype.FT_LOAD_NO_HINTING | freetype.FT_LOAD_NO_BITMAP)
    face.glyph.render(freetype.FT_RENDER_MODE_NORMAL)
    bitmap = face.glyph.bitmap
    if bitmap.pitch < 0 or bitmap.pixel_mode != freetype.FT_PIXEL_MODE_GRAY:
        raise ValueError('unsupported FreeType bitmap format')
    data = list(bitmap.buffer)
    coverage = [data[row * bitmap.pitch + col] for row in range(bitmap.rows) for col in range(bitmap.width)]
    return gid, pixels(face.glyph.bitmap_left, -face.glyph.bitmap_top, bitmap.width, bitmap.rows, coverage)


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('font', type=Path)
    p.add_argument('engine', type=Path)
    args = p.parse_args()
    try:
        face = freetype.Face(str(args.font))
        entries = json.loads(args.engine.read_text())
        if not isinstance(entries, list) or not entries:
            raise ValueError('expected a nonempty list')
        results = []
        for e in entries:
            cp, size = e['codepoint'], e['size']
            if type(size) is not int or not 6 <= size <= 160:
                raise ValueError('unsupported integer pixel size')
            glyph = e['glyph']
            if type(glyph) is not int or not 0 <= glyph <= 0xFFFF:
                raise ValueError('glyph must be an unsigned 16-bit integer')
            gid, ref = reference(face, cp, size)
            if gid != glyph:
                raise ValueError(f'glyph mapping differs for U+{cp:04X}')
            actual = pixels(e['x'], e['y'], e['width'], e['height'], e['coverage'])
            results.append({'codepoint': cp, 'char': chr(cp), 'size': size, **compare(ref, actual)})
        print(json.dumps({'freetype_version': freetype.version(), 'results': results}, indent=2))
        return int(any(r['different'] for r in results))
    except (OSError, ValueError, KeyError, TypeError, freetype.FT_Exception) as error:
        print(f'error: {error}', file=sys.stderr)
        return 2


if __name__ == '__main__':
    sys.exit(main())
