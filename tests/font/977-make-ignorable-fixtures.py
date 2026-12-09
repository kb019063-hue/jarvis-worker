#!/usr/bin/env python3
"""Pinned HB 12.1.0 missing-space output/ink contracts. No engine answers.

CC0 geometric fixtures, built from scratch; fontTools 4.61.1,
uharfbuzz 0.52.0 (HB12.1.0). All outlines are integer rectangles at20px.
"""
import hashlib
import json
from pathlib import Path
import fontTools
from fontTools.fontBuilder import FontBuilder
from fontTools.pens.ttGlyphPen import TTGlyphPen
from fontTools.feaLib.builder import addOpenTypeFeaturesFromString
from fontTools.ttLib.tables._c_m_a_p import CmapSubtable
import uharfbuzz as hb
assert fontTools.version == '4.61.1' and hb.__version__ == '0.52.0' and hb.version_string() == '12.1.0'
HERE=Path(__file__).resolve().parent
SCRIPTS=[('latin','Latn',0x41,0x301,False),('greek','Grek',0x3b1,0x301,False),
 ('cyrillic','Cyrl',0x430,0x301,False),('coptic','Copt',0x2c80,0x301,False),
 ('georgian','Geor',0x10d0,0x301,False),('armenian','Armn',0x531,0x301,False),
 ('hebrew','Hebr',0x5d0,0x5b0,True),('arabic','Arab',0x628,0x64e,True),
 ('syriac','Syrc',0x712,0x730,True),('nko','Nkoo',0x7ca,0x7eb,True),
 ('thaana','Thaa',0x780,0x7a6,True),('thai','Thai',0xe01,0xe48,False),
 ('lao','Laoo',0xe81,0xec8,False),('devanagari','Deva',0x915,0x93c,False),
 ('hangul','Hang',0xac00,0x301,False),('kana','Hira',0x304b,0x3099,False)]
CONTROLS=[0xad,0x34f,0x61c,0x17b4,0x180b,0x180e,0x200b,0x200c,0x200d,0x200e,0x200f,
 0x202a,0x202e,0x2060,0x2061,0x2065,0x2066,0x2069,0xfe00,0xfe0e,0xfe0f,0xfeff,0xfff0,0xfff8,
 0x1d173,0x1d17a,0xe0000,0xe0001,0xe0020,0xe007f,0xe0100,0xe01ef,0xe0fff]
# Taller than the base: a zero-advance RTL notdef must protrude rather
# than being accidentally covered by the following base's solid rectangle.
SHAPES={'.notdef':(500,900,900),'space':(0,0,600),'base':(500,800,1000),
 'second':(400,600,1200),'alt':(700,700,1400),'lig':(900,800,1600),
 'mark':(200,200,0),'mark2':(100,100,0),'control':(250,300,500),
 'cgj':(250,300,500),'zwnj':(250,300,500),'zwj':(250,300,500)}
manifest={'fonttools':fontTools.version,'harfbuzz':hb.version_string(),'license':'CC0-1.0','fonts':{},'cases':[]}
for label in ['space','no-space','unmapped-space','unmapped-no-space','consume-space','consume-no-space']:
    fb=FontBuilder(1000,isTTF=True);fb.setupGlyphOrder(list(SHAPES))
    glyphs={};metrics={}
    for name,(w,h,advance) in SHAPES.items():
        pen=TTGlyphPen(None)
        if w:pen.moveTo((0,0));pen.lineTo((w,0));pen.lineTo((w,h));pen.lineTo((0,h));pen.closePath()
        glyphs[name]=pen.glyph();metrics[name]=(advance,0)
    fb.setupGlyf(glyphs);fb.setupHorizontalMetrics(metrics);fb.setupHorizontalHeader(ascent=1200,descent=-200)
    mapping={0x20:'space',0x41:'base',0x42:'second',0x58:'second',0x59:'alt',0x66:'base',0x69:'second',0x323:'mark2'}
    for _,_,base,mark,_ in SCRIPTS:mapping[base]='base';mapping[mark]='mark'
    if not label.startswith('unmapped'):
        for cp in CONTROLS:mapping[cp]='control'
        mapping.update({0x34f:'cgj',0x200c:'zwnj',0x200d:'zwj'})
    # Selectors have cmap14 coverage, not independent base coverage.
    for cp in [0xfe0f,0xe0100]:mapping.pop(cp,None)
    if label.endswith('no-space'):mapping.pop(0x20)
    fb.setupCharacterMap(mapping)
    fb.setupNameTable({'familyName':'Ignorable977'+label,'styleName':'Regular','uniqueFontIdentifier':'Ignorable977'+label,
                      'fullName':'Ignorable977'+label,'psName':'Ignorable977'+label.replace('-','')})
    fb.setupOS2(sTypoAscender=1200,sTypoDescender=-200,usWinAscent=1400,usWinDescent=200)
    fb.setupPost();fb.setupMaxp();fb.font['head'].created=fb.font['head'].modified=3406620153
    uv=CmapSubtable.newSubtable(14);uv.platformID,uv.platEncID,uv.language=0,5,0;uv.cmap={}
    uv.uvsDict={0xfe0f:[(0x41,'alt'),(0x42,None)]};fb.font['cmap'].tables.append(uv)
    systems=''.join('languagesystem '+sc+' dflt;' for sc in ['DFLT','latn','grek','cyrl','copt','geor','armn','hebr','arab','syrc','nko ','thaa','thai','lao ','dev2','deva','hang','kana'])
    feature=systems+'''
markClass mark <anchor 0 0> @TOP;
markClass mark2 <anchor 0 0> @TOP;
feature liga { sub base second by lig; } liga;
feature mark { pos base [base second alt] <anchor 500 1000> mark @TOP;
 pos ligature lig <anchor 400 1000> mark @TOP ligComponent <anchor 900 1000> mark @TOP; } mark;
feature mkmk { pos mark [mark mark2] <anchor 0 300> mark @TOP; } mkmk;
'''
    if label.startswith('consume'):
        feature+='feature ccmp { script latn; sub cgj by alt; sub zwnj by alt; sub zwj by alt; } ccmp;'
    addOpenTypeFeaturesFromString(fb.font,feature)
    path=HERE/f'977-{label}.ttf';fb.font.save(path,reorderTables=False)
    manifest['fonts'][label]={'sha256':hashlib.sha256(path.read_bytes()).hexdigest()}

def add(label,name,text,script='Latn',rtl=False,public=True,cli=True,visual=None):
    # These inputs have no selected named face at their first slot (or have a
    # genuine missing character): public fallback is intentionally not this
    # direct-face oracle. They remain native direct-face contracts.
    if name in ('leading-selector','controls-only','missing-visible'):public=False
    f=hb.Font(hb.Face((HERE/f'977-{label}.ttf').read_bytes()));f.scale=(1000,1000)
    b=hb.Buffer();b.add_codepoints(list(map(ord,text)));b.script=script;b.direction='rtl' if rtl else 'ltr';b.language='und';hb.shape(f,b)
    rows=[[g.codepoint,p.x_advance,p.y_advance,p.x_offset,p.y_offset,g.cluster] for g,p in zip(b.glyph_infos,b.glyph_positions)]
    if visual is False and rtl:rows.reverse()
    pixels=set();pen=0
    for gid,ax,ay,ox,oy,cl in rows:
        w,h,_=list(SHAPES.values())[gid]
        pixels.update((x,y) for x in range(round((pen+ox)*.02),round((pen+ox+w)*.02)) for y in range(round(oy*.02),round((oy+h)*.02)))
        pen+=ax
    xmin=min((x for x,y in pixels),default=0);ymin=min((y for x,y in pixels),default=0)
    signature=';'.join(f'{x}:{y}' for x,y in sorted((x-xmin,y-ymin) for x,y in pixels))
    manifest['cases'].append({'name':label+'-'+name,'font':label,'text':text,'script':script,'visual_rtl':rtl if visual is None else visual,
      'codepoints':list(map(ord,text)),'rows':rows,'advance':pen*.02,'black_area':len(pixels),
      'ink_extent':max((x for x,y in pixels),default=xmin-1)-xmin+1,'ink_sha256':hashlib.sha256(signature.encode()).hexdigest(),
      'public':public,'cli':cli,
      'cli_diagnostic':label.startswith('consume') and rtl and name.endswith('-joiner')})

for label in manifest['fonts']:
    for cp in CONTROLS:
        # ALM is strong Arabic in the engine; use an Arabic witness so this
        # output-policy test doesn't ask an unrelated itemizer to match HB.
        text=('\u0628' if cp==0x61c else 'A')+chr(cp)
        add(label,f'tail-{cp:X}',text,'Arab' if cp==0x61c else 'Latn',cp==0x61c,
            public=(not label.startswith('unmapped') or cp in (0x200c,0x200d,0xfe0f,0xe0100)),cli=cp not in (0xad,0x202a,0x202e,0x2066,0x2069))
    for name,script,base,mark,rtl in SCRIPTS:
        for tag,text in [('plain',chr(base)),('selector',chr(base)+'\U000e0100'),
                         ('joiner',chr(base)+'\u200d'),('mark',chr(base)+chr(mark)+'\U000e0100')]:
            add(label,name+'-'+tag,text,script,rtl,public=(not label.startswith('unmapped') or tag in ('plain','selector','joiner')))
        if rtl:add(label,name+'-logical-selector',chr(base)+'\U000e0100',script,rtl,visual=False,cli=False)
    for name,text in [('default-vs','B\ufe0f'),('ligature','AB'),('ligature-mark','AB\u0301'),
                      ('ligature-mark-selector','AB\u0301\U000e0100'),('mark-chain','A\u0301\u0323\U000e0100'),
                      ('zwnj-middle','A\u200cB'),('cgj-middle','A\u034fB'),('cgj-block','A\u0301\u034f\u0323'),
                      ('leading-selector','\U000e0100A'),('leading-cgj','\u034fA'),
                      ('two-controls','A\U000e0100\u200d'),('controls-only','\U000e0100\u200d'),
                      ('missing-visible','A\u0378\U000e0100')]:
        add(label,name,text,public=not label.startswith('unmapped') or name not in ('cgj-middle','cgj-block','leading-cgj'),cli=name not in ('missing-visible',))
(HERE/'977-ignorable-oracle.json').write_text(json.dumps(manifest,indent=2,ensure_ascii=False)+'\n')
print(len(manifest['cases']),'pinned HarfBuzz contracts,',len(manifest['fonts']),'fonts')
