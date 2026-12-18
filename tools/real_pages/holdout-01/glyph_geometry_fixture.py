#!/usr/bin/env python3
"""Create a deterministic synthetic TrueType geometry fixture under build/."""
from pathlib import Path
from fontTools.fontBuilder import FontBuilder
from fontTools.pens.ttGlyphPen import TTGlyphPen

# The existing glyph oracle's 15 label codepoints, deliberately repurposed.
CHARS = 'UpdateCnclofirm'
assert len(CHARS) == len(set(CHARS)) == 15


def glyph(points, curve=False):
    p = TTGlyphPen(None)
    p.moveTo(points[0])
    if curve:
        p.qCurveTo(points[1], points[2])
        for point in points[3:]:
            p.lineTo(point)
    else:
        for point in points[1:]:
            p.lineTo(point)
    p.closePath()
    return p.glyph()


def create(path):
    font = FontBuilder(1024, isTTF=True)
    names = ['.notdef'] + [f'g{i}' for i in range(15)]
    font.setupGlyphOrder(names)
    font.setupCharacterMap({ord(c): names[i + 1] for i, c in enumerate(CHARS)})
    empty = TTGlyphPen(None).glyph()
    glyphs = {'.notdef': empty}
    for i in range(15):
        offset = (i % 5) * 31 + 53
        if i < 5:
            points = [(offset, 90), (offset, 760), (offset + 250, 760), (offset + 250, 90)]
        elif i < 10:
            points = [(offset, 90), (offset + 200, 760), (offset + 450, 760), (offset + 250, 90)]
        else:
            points = [(offset, 90), (offset - 100, 760), (offset + 350, 760), (offset + 350, 90)]
        glyphs[names[i + 1]] = glyph(points, curve=i >= 10)
    font.setupGlyf(glyphs)
    # Match each glyph's declared left sidebearing to its outline xMin. If it
    # differs, FreeType translates the loaded outline to honor hmtx while the
    # engine does not, confounding this raster-only control.
    metrics = {'.notdef': (1024, 0)}
    for name in names[1:]:
        glyphs[name].recalcBounds(font.font['glyf'])
        metrics[name] = (1024, glyphs[name].xMin)
    font.setupHorizontalMetrics(metrics)
    font.setupHorizontalHeader(ascent=850, descent=-174)
    font.setupNameTable({'familyName': 'GeometryFixture', 'styleName': 'Regular',
                         'uniqueFontIdentifier': 'GeometryFixture 1', 'fullName': 'GeometryFixture Regular',
                         'psName': 'GeometryFixture-Regular'})
    font.setupOS2(sTypoAscender=850, sTypoDescender=-174, usWinAscent=850, usWinDescent=174)
    font.setupPost()
    font.setupMaxp()
    # Avoid timestamp-dependent output.
    font.font['head'].created = font.font['head'].modified = 3406620153
    font.font.recalcTimestamp = False
    font.save(str(path))


if __name__ == '__main__':
    output = Path('build/glyph-geometry-fixture.ttf')
    output.parent.mkdir(parents=True, exist_ok=True)
    create(output)
    print(output)
