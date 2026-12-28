#!/usr/bin/env python3
"""Generate independent metrics/cmap oracles using fontTools 4.69.1.

PYTHONPATH=build/656-python-deps python3 tests/font/656-make-range-fixtures.py
Ahem source is public-domain/CC0; see README.md for its embedded notice.
"""
import hashlib
import json
from pathlib import Path
from fontTools import version
from fontTools.ttLib import TTFont

root = Path(__file__).resolve().parents[2]
source = root / 'tests/wpt/fonts/Ahem.ttf'
manifest = {'fonttools': version, 'source_sha256': hashlib.sha256(source.read_bytes()).hexdigest(), 'fonts': {}}
for label, multiplier in [('narrow', 1), ('wide', 2), ('missing', 3)]:
    font = TTFont(source, recalcTimestamp=False)
    upem = font['head'].unitsPerEm
    for glyph, (_, bearing) in list(font['hmtx'].metrics.items()):
        font['hmtx'].metrics[glyph] = (upem * multiplier, bearing)
    x_glyph, y_glyph = font.getBestCmap()[0x58], font.getBestCmap()[0x59]
    for table in font['cmap'].tables:
        if table.isUnicode():
            table.cmap[0x5d0] = x_glyph
            table.cmap[0x5d1] = y_glyph
        if label == 'missing':
            table.cmap.pop(0x58, None)
    path = Path(__file__).with_name('656-' + label + '.ttf')
    font.save(path, reorderTables=False)
    check = TTFont(path, recalcTimestamp=False, checkChecksums=2)
    cmap = check.getBestCmap()
    manifest['fonts'][path.name] = {
        'sha256': hashlib.sha256(path.read_bytes()).hexdigest(),
        'bytes': path.stat().st_size,
        'Hebrew_Alef_advance_at_20px': check['hmtx'][cmap[0x5d0]][0] * 20 / upem,
        'Hebrew_Bet_advance_at_20px': check['hmtx'][cmap[0x5d1]][0] * 20 / upem,
        'units_per_em': check['head'].unitsPerEm,
        'X_advance_at_20px': None if 0x58 not in cmap else check['hmtx'][cmap[0x58]][0] * 20 / upem,
        'Y_advance_at_20px': check['hmtx'][cmap[0x59]][0] * 20 / upem,
        'X_present': 0x58 in cmap,
    }
Path(__file__).with_name('656-range-oracle.json').write_text(json.dumps(manifest, indent=2) + '\n')
print(json.dumps(manifest, indent=2))
