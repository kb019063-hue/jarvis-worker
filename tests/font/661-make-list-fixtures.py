#!/usr/bin/env python3
"""Independent fontTools 4.69.1 cmap/advance fixtures for named-list fallback.

PYTHONPATH=build/661-python-deps python3 tests/font/661-make-list-fixtures.py
Source Ahem's public-domain/CC0 notice is recorded in README.md.
"""
import hashlib
import json
from pathlib import Path
from fontTools import version
from fontTools.ttLib import TTFont

ROOT = Path(__file__).resolve().parents[2]
source = ROOT / 'tests/wpt/fonts/Ahem.ttf'
manifest = {'fonttools': version, 'source_sha256': hashlib.sha256(source.read_bytes()).hexdigest(), 'fonts': {}}
for label, multiplier, points in [
    ('first', 1, {0x20:0x20, 0x58:0x58, 0x5d0:0x58, 0x1f600:0x58}),
    ('second', 2, {0x20:0x20, 0x59:0x59, 0x5d1:0x59}),
    ('third', 3, {0x20:0x20, 0x58:0x58, 0x59:0x59, 0x5a:0x5a, 0x5d0:0x58, 0x5d1:0x59}),
]:
    font = TTFont(source, recalcTimestamp=False)
    cmap = font.getBestCmap()
    mapping = {cp:cmap[original] for cp,original in points.items()}
    from fontTools.ttLib.tables._c_m_a_p import CmapSubtable
    # Full Unicode format 12 and BMP format 4, independently generated.
    tables = []
    for fmt, encoding in [(4, 1), (12, 10)]:
        table = CmapSubtable.newSubtable(fmt)
        table.platformID, table.platEncID, table.language = 3, encoding, 0
        table.cmap = {cp:glyph for cp,glyph in mapping.items() if fmt == 12 or cp <= 0xffff}
        tables.append(table)
    font['cmap'].tables = tables
    upem = font['head'].unitsPerEm
    for glyph, (_, bearing) in list(font['hmtx'].metrics.items()):
        font['hmtx'].metrics[glyph] = (upem * multiplier, bearing)
    family = 'List' + label.title() + '661'
    for record in font['name'].names:
        if record.nameID in (1, 4, 6, 16):
            record.string = family.encode(record.getEncoding())
        elif record.nameID in (2, 17):
            record.string = 'Regular'.encode(record.getEncoding())
    path = Path(__file__).with_name('661-' + label + '.ttf')
    font.save(path, reorderTables=False)
    check = TTFont(path, recalcTimestamp=False, checkChecksums=2)
    result = check.getBestCmap()
    assert set(result) == set(points)
    assert check['name'].getDebugName(16) == family
    manifest['fonts'][path.name] = {
        'family': check['name'].getDebugName(16), 'sha256': hashlib.sha256(path.read_bytes()).hexdigest(),
        'bytes': path.stat().st_size, 'units_per_em': check['head'].unitsPerEm,
        'advance_at_20px': {f'U+{cp:04X}':check['hmtx'][glyph][0]*20/upem for cp,glyph in sorted(result.items())},
    }
Path(__file__).with_name('661-list-oracle.json').write_text(json.dumps(manifest, indent=2)+'\n')
print(json.dumps(manifest, indent=2))
