#!/usr/bin/env python3
"""Compare 180 Chromium glyphs to FreeType. Exit 0 only for exact coverage.

Usage: PYTHONPATH=build/python-deps python3 glyph_matrix_compare.py FONT.ttf IMAGE.png
The image is the fixed 576x720 opaque grayscale matrix made by
 glyph_matrix_reference.cjs. Report every isolated glyph separately. An
aggregate improvement is never used as a substitute for equality.
"""
import argparse
import json
from PIL import Image
import freetype
from glyph_coverage_oracle import compare, pixels

CHARS = list(dict.fromkeys('Updat eCnclofirm'.replace(' ', '')))
SIZES = (13, 13.3333, 16)
PHASES = (0, 0.25, 0.5, 0.75)


def ft_glyph(face, cp, size, phase):
    face.set_char_size(round(size * 64))
    face.set_transform(freetype.Matrix(65536,0,0,65536), freetype.Vector(round(phase*64),0))
    gid = face.get_char_index(cp)
    if not gid:
        raise ValueError(f'missing glyph U+{cp:04X}')
    face.load_glyph(gid, freetype.FT_LOAD_NO_HINTING | freetype.FT_LOAD_NO_BITMAP)
    face.glyph.render(freetype.FT_RENDER_MODE_NORMAL)
    b = face.glyph.bitmap
    if b.pitch < 0 or b.pixel_mode != freetype.FT_PIXEL_MODE_GRAY:
        raise ValueError('unsupported FreeType bitmap format')
    data = list(b.buffer)
    cov = [data[y*b.pitch+x] for y in range(b.rows) for x in range(b.width)]
    mask = pixels(face.glyph.bitmap_left,-face.glyph.bitmap_top,b.width,b.rows,cov)
    if any(not (-8 <= x < 40 and -32 <= y < 16) for x,y in mask):
        raise ValueError('glyph exceeds control tile')
    return mask


def compare_matrix(face, image):
    if image.size != (576,720):
        raise ValueError('expected a 576 by 720 image')
    image = image.convert('RGBA')
    rows=[]; i=0
    for ch in CHARS:
        for size in SIZES:
            for phase in PHASES:
                left,top=(i%12)*48,(i//12)*48
                actual={}
                for y in range(48):
                    for x in range(48):
                        r,g,b,a=image.getpixel((left+x,top+y))
                        if r != g or g != b or a != 255:
                            raise ValueError('expected opaque grayscale pixels')
                        if r != 255:
                            actual[(x-8,y-32)] = 255-r
                ref=ft_glyph(face,ord(ch),size,phase)
                rows.append({'char':ch,'size':size,'phase':phase,**compare(ref,actual)})
                i+=1
    return rows


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('font'); p.add_argument('image'); args=p.parse_args()
    try:
        face=freetype.Face(args.font)
        with Image.open(args.image) as image:
            rows=compare_matrix(face,image)
    except (OSError,ValueError,freetype.FT_Exception) as e:
        p.exit(2,f'error: {e}\n')
    print(json.dumps({'freetype_version':freetype.version(),'cases':rows},indent=2))
    return int(any(row['different'] for row in rows))

if __name__ == '__main__':
    raise SystemExit(main())
