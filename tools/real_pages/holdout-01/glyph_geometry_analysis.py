#!/usr/bin/env python3
"""Compare synthetic straight and curved glyph masks with FreeType, byte exactly.

Requires an engine build, fonttools and freetype-py; creates files only in build/.
The FreeType reference is a layer oracle, not proof of Chromium or H3 parity.
"""
import json
from pathlib import Path
import subprocess
import sys

import freetype
from fontTools.ttLib import TTFont
from glyph_coverage_oracle import pixels, reference
from glyph_geometry_fixture import CHARS, create
from glyph_quantization_experiment import BUILD, ROOT


def main():
    fixture = BUILD / 'glyph-geometry-fixture.ttf'
    create(fixture)
    runner = ROOT / 'tools/real_pages/holdout-01/glyph_quantization_experiment.py'
    subprocess.run([sys.executable, str(runner), str(fixture)], cwd=ROOT, check=True)
    face = freetype.Face(str(fixture))
    # A separate synthetic sidebearing perturbation, not part of the geometry
    # table: alter only hmtx of U and compare raw outlines and engine masks.
    altered = BUILD / 'glyph-geometry-lsb.ttf'
    tt = TTFont(str(fixture))
    glyph_name = tt.getBestCmap()[ord('U')]
    advance, left = tt['hmtx'][glyph_name]
    tt['hmtx'][glyph_name] = (advance, left + 128)
    tt.recalcTimestamp = False
    tt.save(str(altered))
    changed = freetype.Face(str(altered))
    outlines, masks = [], []
    for f, filename in ((face, fixture), (changed, altered)):
        f.set_char_size(16 * 64)
        f.load_char('U', freetype.FT_LOAD_NO_HINTING | freetype.FT_LOAD_NO_BITMAP)
        outlines.append(list(f.glyph.outline.points))
        out = subprocess.check_output([str(BUILD / 'glyph-quantization-baseline'),
                                       str(filename), '16', '55'], text=True)
        masks.append(json.loads(out)[0])
    shifts = {(b[0] - a[0], b[1] - a[1]) for a, b in zip(*outlines)}
    if len(outlines[0]) != len(outlines[1]) or not outlines[0]:
        raise ValueError('unexpected outline point counts')
    print(f'16px sidebearing control: FreeType coordinate shifts={sorted(shifts)} '
          f'(1/64px); engine output identical={masks[0] == masks[1]}', flush=True)
    groups = {'axis': CHARS[:5], 'diagonal': CHARS[5:10], 'quadratic': CHARS[10:]}
    pairs = [('baseline', 'baseline'), ('quant4', 'baseline'), ('sub64', 'baseline'),
             ('quant64', 'sub64'), ('sub64flat', 'baseline'), ('quant64flat', 'sub64flat')]
    print('--- Geometry groups: exact byte differences, mended, lost ---', flush=True)
    for size in (13, 16):
        for name, compared in pairs:
            def load(variant):
                data = json.loads((BUILD / f'glyph-quantization-{variant}-{size}.json').read_text())
                return {entry['codepoint']: entry for entry in data}

            entries, previous = load(name), load(compared)
            if len(entries) != 15 or len(previous) != 15:
                raise ValueError('missing or duplicate glyphs')
            for group, characters in groups.items():
                ink = different = at4 = maximum = mended = lost = 0
                for character in characters:
                    cp = ord(character)
                    entry, old = entries[cp], previous[cp]
                    gid, oracle = reference(face, cp, size)
                    if entry['glyph'] != gid or old['glyph'] != gid:
                        raise ValueError('glyph mapping differs')
                    def mask(e):
                        return pixels(e['x'], e['y'], e['width'], e['height'], e['coverage'])
                    actual, before = mask(entry), mask(old)
                    for p in oracle.keys() | actual.keys() | before.keys():
                        r, a, b = oracle.get(p, 0), actual.get(p, 0), before.get(p, 0)
                        ink += bool(r or a)
                        different += r != a
                        at4 += abs(r - a) >= 4
                        maximum = max(maximum, abs(r - a))
                        mended += r != b and r == a
                        lost += r == b and r != a
                print(f'{size}px {name} vs {compared} {group}: ink={ink} different={different} '
                      f'>=4={at4} max={maximum} mended={mended} lost={lost}', flush=True)


if __name__ == '__main__':
    main()
