#!/usr/bin/env python3
"""Pinned independent Indic normalization contracts; no engine tables imported.

Requires fontTools 4.61.1, uharfbuzz 0.52.0 (HarfBuzz 12.1.0),
unicodedata2 17.0.0. Fonts derive from Phase927's CC0 Ahem fixture.
"""
import hashlib
import json
from pathlib import Path
import fontTools
from fontTools.ttLib import TTFont
from fontTools.ttLib.tables._c_m_a_p import CmapSubtable
from fontTools.pens.ttGlyphPen import TTGlyphPen
from fontTools.feaLib.builder import addOpenTypeFeaturesFromString
import unicodedata2 as ud
import uharfbuzz as hb

assert fontTools.version == '4.61.1' and hb.__version__ == '0.52.0'
assert hb.version_string() == '12.1.0' and ud.unidata_version == '17.0.0'
HERE = Path(__file__).resolve().parent
composites = [c for c in range(0x900, 0x980) if ud.decomposition(chr(c))]
assert composites == [0x929, 0x931, 0x934, *range(0x958, 0x960)]
manifest = {'fonttools': fontTools.version, 'harfbuzz': hb.version_string(),
            'unicode': ud.unidata_version, 'fonts': {}, 'cases': []}
for label in ['full', 'no-base', 'no-nukta', 'no-composite', 'nominal', 'no-ignorable', 'no-space']:
    f = TTFont(HERE/'927-whole.ttf', recalcTimestamp=False)
    mapping = f.getBestCmap().copy()
    # Non-selector ignorables have a nominal empty, non-GDEF-mark glyph:
    # retain same-face context without confounding hidden GPOS offsets.
    for cp in [0x34f,0x200c,0x200d]: mapping[cp] = mapping[0x20]
    for cp in [0xfe0f,0xe0100]: mapping.pop(cp, None)
    if label in ('no-ignorable','no-space'):
        for cp in [0x34f,0x200c,0x200d]: mapping.pop(cp, None)
    if label == 'no-space': mapping.pop(0x20)
    ka_base = mapping[0x915]
    order = f.getGlyphOrder()[:]
    # Distinct nominal/composed glyphs make recomposition observable, unlike
    # a cmap alias. Components, GSUB and both GPOS anchor stages remain visible.
    for i, cp in enumerate(composites):
        name = f'nukta955_{cp:X}'
        pen = TTGlyphPen(None)
        width = 500 + 50*i
        pen.moveTo((0,0)); pen.lineTo((width,0)); pen.lineTo((width,800)); pen.lineTo((0,800)); pen.closePath()
        f['glyf'][name] = pen.glyph(); f['hmtx'].metrics[name] = (1500+100*i, 0)
        order.append(name); mapping[cp] = name
    # Distinct glyphs/outlines make canonical mark order observable; cmap
    # aliases would let an incorrectly unsorted span pass a glyph-row oracle.
    marks = ['mark927','altmark927']
    for i, cp in enumerate([0x300,0x301,0x315,0x323]):
        name = f'mark955_{cp:X}'; width = 100+50*i; height = 100+50*i
        pen=TTGlyphPen(None); pen.moveTo((0,0)); pen.lineTo((width,0)); pen.lineTo((width,height)); pen.lineTo((0,height)); pen.closePath()
        f['glyf'][name]=pen.glyph(); f['hmtx'].metrics[name]=(0,0)
        order.append(name); marks.append(name); mapping[cp]=name
    f.setGlyphOrder(order)
    if label in ['no-base', 'nominal']:
        for cp in {int(ud.decomposition(chr(c)).split()[0],16) for c in composites}:
            mapping.pop(cp, None)
    if label in ['no-nukta', 'nominal']: mapping.pop(0x93c, None)
    if label == 'no-composite':
        for cp in composites: mapping.pop(cp)
    tables = []
    for fmt, enc in [(4,1),(12,10)]:
        t=CmapSubtable.newSubtable(fmt); t.platformID,t.platEncID,t.language=3,enc,0
        t.cmap={cp:g for cp,g in mapping.items() if fmt==12 or cp<=0xffff}; tables.append(t)
    t=CmapSubtable.newSubtable(14); t.platformID,t.platEncID=0,5; t.cmap={}
    t.uvsDict={0xfe0f:[(0x929,'alt927'),(0x958,None),(0x93c,'altmark927')]}
    tables.append(t); f['cmap'].tables=tables
    # Rebuild tables rather than append features to an existing layout.
    for table in ('GSUB','GPOS','GDEF'):
        if table in f: del f[table]
    bases = ' '.join(['extension927', ka_base, *[f'nukta955_{c:X}' for c in composites]])
    fea = '''languagesystem DFLT dflt; languagesystem dev2 dflt; languagesystem deva dflt; languagesystem latn dflt;
markClass ['''+' '.join(marks)+'''] <anchor 0 0> @TOP;
feature ccmp { script dev2; sub extension927 by alt927; } ccmp;
feature mark { pos base ['''+bases+''' alt927] <anchor 500 1000> mark @TOP; } mark;
feature mkmk { pos mark ['''+' '.join(marks)+'''] <anchor 0 300> mark @TOP; } mkmk;'''
    addOpenTypeFeaturesFromString(f, fea)
    for r in f['name'].names:
        if r.nameID in (1,4,6,16): r.string=('Nukta955'+label.replace('-','')).encode(r.getEncoding())
    path=HERE/f'955-{label}.ttf'; f.save(path,reorderTables=False)
    manifest['fonts'][label]={'sha256':hashlib.sha256(path.read_bytes()).hexdigest()}

def add(label, name, text, fragments=None):
    face=hb.Face((HERE/f'955-{label}.ttf').read_bytes()); font=hb.Font(face); font.scale=(face.upem,face.upem)
    rows=[]; pixels=set(); pen=0; off=0
    # Explicit Devanagari then Latin X run, as in the independent927 oracle.
    runs=[(label,text[:-1],'Deva'),(label,'X','Latn')] if text.endswith('X') else [(label,text,'Deva')]
    if fragments is not None: runs=fragments
    for face_label, chosen, sc in runs:
        face=hb.Face((HERE/f'955-{face_label}.ttf').read_bytes()); font=hb.Font(face); font.scale=(face.upem,face.upem)
        b=hb.Buffer(); b.add_codepoints(list(map(ord,chosen))); b.direction='ltr'; b.script=sc; b.language='und'; hb.shape(font,b)
        f=TTFont(HERE/f'955-{face_label}.ttf')
        for g,p in zip(b.glyph_infos,b.glyph_positions):
            rows.append([g.codepoint,p.x_advance,p.y_advance,p.x_offset,p.y_offset,off+g.cluster])
            glyph=f['glyf'][f.getGlyphName(g.codepoint)]
            if glyph.numberOfContours:
                left,right=[round((pen+p.x_offset+v)*20/face.upem) for v in (glyph.xMin,glyph.xMax)]
                bot,top=[round((p.y_offset+v)*20/face.upem) for v in (glyph.yMin,glyph.yMax)]
                pixels.update((x,y) for x in range(left,right) for y in range(bot,top))
            pen+=p.x_advance
        off+=len(chosen)
    xmin=min(x for x,y in pixels); ymin=min(y for x,y in pixels)
    signature=';'.join(f'{x}:{y}' for x,y in sorted((x-xmin,y-ymin) for x,y in pixels))
    ink_sha256=hashlib.sha256(signature.encode()).hexdigest()
    target=manifest.setdefault('fragments',[]) if fragments is not None else manifest['cases']
    target.append({'name':label+'-'+name,'font':label,'text':text,'codepoints':list(map(ord,text)),
        'rows':rows,'advance':pen*20/face.upem,'black_area':len(pixels),
        'ink_extent':max(x for x,y in pixels)-min(x for x,y in pixels)+1, 'ink_sha256':ink_sha256})

for label in manifest['fonts']:
    for cp in composites:
        add(label,f'{cp:X}',chr(cp)+'X')
        if label == 'full' or label == 'no-composite':
            parts=''.join(chr(int(v,16)) for v in ud.decomposition(chr(cp)).split())
            for tag, text in [('expanded',parts),('mark',chr(cp)+'\u0301'),('zero-class',chr(cp)+'\u034f'),
                              ('remote-mark',chr(cp)+'\u0915\u0301'),('vs',chr(cp)+'\ufe0f'),
                              ('unsupported-vs',chr(cp)+'\U000e0100')]:
                add(label,f'{cp:X}-{tag}',text+'X')
for name,text in [('plain-order','\u0915\u0301\u0323'),('leading-order','\u0301\u0323\u0915'),('order','\u0958\u0315\u0323'),('block','\u0928\u0301\u093c'),
                  ('cgj-block','\u0928\u034f\u093c'),('mark-uvs','\u0928\u093c\ufe0f'),
                  ('matra-barrier','\u0929\u093e'),('mixed','\u0958\u0929'),
                  ('zero-width-nonmark','\u0929\u200d'),('zwnj','\u0929\u200c')]:
    add('full',name,text+'X')
    if name in ('cgj-block','zero-width-nonmark','zwnj'):
        add('no-ignorable',name,text+'X')
for cp in [0x929,0x934,0x958]:
    add('no-ignorable',f'{cp:X}-cgj',chr(cp)+'\u034fX')
for name,text in [('bare-cgj','\u0929\u034f'),('cgj-block','\u0928\u034f\u093c'),
                  ('excluded-cgj','\u0958\u034f'),('supported-vs','\u0929\ufe0f'),
                  ('unsupported-vs','\u0934\U000e0100'),('default-vs','\u0958\ufe0f'),
                  ('joiner','\u0929\u200d'),('nonjoiner','\u0929\u200c')]:
    add('no-space',name,text)
for count in [31,32,33,64]:
    add('full',f'long-{count}', '\u0958'+'\u0315'*(count-2)+'\u0323'+'X')
# In the public matcher these inherited marks are a separate face fragment,
# not an Indic-normalized run. CGJ must not be newly retained in that fragment.
# Derive independent ink from HB on the actual two faces; invisible CGJ in
# the mark-only run is removed by HB when no space cmap is available.
for label in ['full','no-ignorable','no-space']:
    for mark in ['\u0301','\u0323']:
        text='\u0931'+mark+'\u034f'
        add(label,'fragment-'+f'{ord(mark):X}',text,
            [('full',text[:1],'Deva'),(label,text[1:],'Zinh')])
(HERE/'955-nukta-oracle.json').write_text(json.dumps(manifest,indent=2,ensure_ascii=False)+'\n')
print(len(manifest['cases']), 'pinned HarfBuzz contracts')
