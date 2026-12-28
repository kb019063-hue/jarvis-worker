#!/usr/bin/env python3
"""Independent fontTools cmap14 fixture and HarfBuzz exact-shaping oracle.

PYTHONPATH=build/684-python-deps python3 tests/font/684-make-variation-fixture.py
Ahem public-domain/CC0 attribution is in tests/font/README.md.
"""
import hashlib
import json
from pathlib import Path
from fontTools import version
from fontTools.ttLib import TTFont
from fontTools.ttLib.tables._c_m_a_p import CmapSubtable
import uharfbuzz as hb

ROOT = Path(__file__).resolve().parents[2]
source = ROOT/'tests/wpt/fonts/Ahem.ttf'
font = TTFont(source, recalcTimestamp=False)
names = font.getBestCmap()
x, y, z, space = [names[ord(ch)] for ch in 'XYZ ']
upem = font['head'].unitsPerEm
for glyph, (_, bearing) in list(font['hmtx'].metrics.items()):
    font['hmtx'].metrics[glyph] = (upem, bearing)
font['hmtx'].metrics[y] = (upem*2, 0)
font['hmtx'].metrics[z] = (upem*3, 0)
mapping = {0x20:space, 0x58:x, 0x59:x, 0x5a:x, 0xc5:x, 0x41:x, 0x30a:x, 0x5d0:x, 0x5d1:x, 0x1f600:x}
tables = []
for fmt, enc in [(4,1),(12,10)]:
    t = CmapSubtable.newSubtable(fmt)
    t.platformID, t.platEncID, t.language = 3,enc,0
    t.cmap = {cp:g for cp,g in mapping.items() if fmt == 12 or cp <= 0xffff}
    tables.append(t)
t = CmapSubtable.newSubtable(14)
t.platformID, t.platEncID, t.language = 0,5,0
t.cmap = {}
t.uvsDict = {
    0xfe00: [(0x58,None), (0x59,None), (0x5a,None)], # one compressed default range
    0xfe0e: [(0x58,None)],
    0xfe0f: [(0x58,y), (0x59,None), (0xc5,y), (0x30a,y), (0x5d0,y), (0x1f600,z)],
    0xe0100: [(0x58,z), (0x59,None)],
    0xe01ef: [(0x58,y)],
}
tables.append(t)
font['cmap'].tables = tables
for record in font['name'].names:
    if record.nameID in (1,4,6,16): record.string = 'Variation684'.encode(record.getEncoding())
    elif record.nameID in (2,17): record.string = 'Regular'.encode(record.getEncoding())
path = Path(__file__).with_name('684-variation.ttf')
font.save(path, reorderTables=False)
check = TTFont(path, recalcTimestamp=False, checkChecksums=2)
uvs = next(t for t in check['cmap'].tables if t.format == 14)
assert {vs:sorted(rows) for vs,rows in uvs.uvsDict.items()} == {vs:sorted(rows) for vs,rows in t.uvsDict.items()}
assert check.getBestCmap() == mapping
face = hb.Face(path.read_bytes())
hfont = hb.Font(face)
hfont.scale = (face.upem,face.upem)
cases = [
    ('ordinary',[0x58,0x59,0x58],'Latn','ltr'),
    ('default',[0x58,0xfe0e,0x58],'Latn','ltr'),
    ('nondefault',[0x58,0xfe0f,0x58],'Latn','ltr'),
    ('default-range',[0x58,0xfe00,0x59,0xfe00,0x5a,0xfe00],'Latn','ltr'),
    ('supplementary-base',[0x1f600,0xfe0f,0x58],'Zyyy','ltr'),
    ('supplementary-selector',[0x58,0xe0100,0x58],'Latn','ltr'),
    ('last-selector',[0x58,0xe01ef,0x58],'Latn','ltr'),
    ('unknown-selector',[0x58,0xfe01,0x58],'Latn','ltr'),
    ('unmapped-base',[0x5a,0xfe0f,0x58],'Latn','ltr'),
    ('leading-selector',[0xfe0f,0x58],'Latn','ltr'),
    ('repeated-selector',[0x58,0xfe0f,0xfe0f,0x58],'Latn','ltr'),
    ('precomposed',[0xc5,0xfe0f,0x58],'Latn','ltr'),
    ('mark-selected',[0x41,0x30a,0xfe0f,0x58],'Latn','ltr'),
    ('hebrew',[0x5d0,0xfe0f,0x5d1],'Hebr','rtl'),
    ('selector-only',[0xfe0f],'Zyyy','ltr'),
]
manifest = {'fonttools':version, 'uharfbuzz':hb.__version__, 'harfbuzz':hb.version_string(),
            'source_sha256':hashlib.sha256(source.read_bytes()).hexdigest(),
            'font_sha256':hashlib.sha256(path.read_bytes()).hexdigest(), 'bytes':path.stat().st_size,
            'units_per_em':upem, 'uvs':{f'{vs:X}':[(f'{cp:X}',g) for cp,g in rows] for vs,rows in uvs.uvsDict.items()},
            'glyphs':{g:{'id':check.getGlyphID(g),'advance':check['hmtx'][g][0]} for g in [x,y,z,space]}, 'cases':[]}
for name,cps,script,direction in cases:
    buf = hb.Buffer()
    buf.add_codepoints(cps)
    buf.script,buf.direction,buf.language = script,direction,'und'
    hb.shape(hfont,buf)
    rows = [[g.codepoint,p.x_advance,p.y_advance,p.x_offset,p.y_offset,g.cluster]
            for g,p in zip(buf.glyph_infos,buf.glyph_positions)]
    manifest['cases'].append({'name':name,'codepoints':cps,'script':script,'direction':direction,'rows':rows})
Path(__file__).with_name('684-variation-oracle.json').write_text(json.dumps(manifest,indent=2)+'\n')
print(json.dumps(manifest,indent=2))
