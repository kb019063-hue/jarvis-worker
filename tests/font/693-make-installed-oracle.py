#!/usr/bin/env python3
"""Independent cmap readback and HarfBuzz expected installed-face runs.

Existing 686 Ahem derivatives are reused; only the disjoint second installed
face is new. Expected family decisions are explicit CSS contracts, not HB's.
"""
import hashlib
import json
from pathlib import Path
from fontTools import version
from fontTools.ttLib import TTFont
import uharfbuzz as hb

HERE=Path(__file__).resolve().parent
font=TTFont(HERE/'686-default.ttf',recalcTimestamp=False)
x=font.getBestCmap()[ord('X')]
# Q supplies another independently named, square Ahem outline.
z=font.getBestCmap()[ord('Q')]
# Its sentinel Q is a 3em advance; give the second UVS a 4em advance.
font['hmtx'].metrics[z]=(font['head'].unitsPerEm*4,0)
for t in font['cmap'].tables:
    t.ensureDecompiled()
    if t.format in (4,12):t.cmap={0x20:font.getBestCmap()[0x20],0xe001:x,0xe004:x,ord('Q'):z}
    if t.format==14:t.uvsDict={0xfe0f:[(0xe001,z)]}
for r in font['name'].names:
    if r.nameID in (1,4,6,16):r.string='InstalledSecond693'.encode(r.getEncoding())
path=HERE/'693-second.ttf';font.save(path,reorderTables=False)
manifest={'fonttools':version,'uharfbuzz':hb.__version__,'harfbuzz':hb.version_string(),'fonts':{},'cases':[]}
paths={'plain':HERE/'686-plain.ttf','variant':HERE/'686-variant.ttf','default':HERE/'686-default.ttf','second':path}
for label,path in paths.items():
    f=TTFont(path,recalcTimestamp=False,checkChecksums=2)
    manifest['fonts'][label]={'path':path.name,'sha256':hashlib.sha256(path.read_bytes()).hexdigest(),
                            'sentinel':f['hmtx'][f.getBestCmap()[ord('Q')]][0]*20/f['head'].unitsPerEm,
                            'uvs':{f'{vs:X}':[(f'{cp:X}',g) for cp,g in rows] for t in f['cmap'].tables if t.format==14 for vs,rows in t.uvsDict.items()}}
check=TTFont(paths['second'])
assert check.getBestCmap().get(0xe001)==x
assert next(t for t in check['cmap'].tables if t.format==14).uvsDict=={0xfe0f:[(0xe001,z)]}
assert check['hmtx'][z][0]==4000
cases=[
 ('ordinary','XXX',['plain']*3,['variant'],False,'ltr'),
 ('installed-variant','X\ufe0fXX',['variant']*2+['plain']*2,['variant'],False,'ltr'),
 ('text-selector','X\ufe0eXX',['variant']*2+['plain']*2,['variant'],False,'ltr'),
 ('loaded-miss-then-variant','X\ufe0fXX',['variant']*2+['plain']*2,['plain','variant'],False,'ltr'),
 ('installed-default','X\ufe0fXX',['default']*2+['plain']*2,['default','variant'],False,'ltr'),
 ('named-before-installed','X\ufe0fXX',['default']*2+['plain']*2,['variant'],True,'ltr'),
 ('heart','\u2764\ufe0fXX',['variant']*2+['plain']*2,['variant'],False,'ltr'),
 ('supplementary-base','\U0001f600\ufe0fXX',['variant']*2+['plain']*2,['variant'],False,'ltr'),
 ('uvs-only-base','\u2603\ufe0fXX',['variant']*2+['plain']*2,['variant'],False,'ltr'),
 ('missing-sequence','Z\ufe0fXX',['plain']*4,['variant'],False,'ltr'),
 ('other-selector','X\U000e0100XX',['plain']*4,['variant'],False,'ltr'),
 ('repeated-selector','X\ufe0f\ufe0fXX',['variant']*3+['plain']*2,['variant'],False,'ltr'),
 ('rtl','\u05d0\u05d0\ufe0f\u05d1',['plain','variant','variant','plain'],['variant'],False,'rtl'),
 ('growth','X\ufe0f\ue001\ufe0fX\ufe0f',['variant']*2+['second']*2+['variant']*2,['variant','second'],False,'ltr'),
]
for name,text,labels,fallbacks,named,direction in cases:
    cps=list(map(ord,text));offsets=[];offset=0
    for ch in text:offsets.append(offset);offset+=len(ch.encode())
    segments=[];i=0
    while i<len(cps):
        end=i+1
        while end<len(cps) and labels[end]==labels[i]:end+=1
        face=hb.Face(paths[labels[i]].read_bytes());hf=hb.Font(face);hf.scale=(face.upem,face.upem)
        buf=hb.Buffer();buf.add_codepoints(cps[i:end]);buf.direction=direction;buf.script='Hebr' if direction=='rtl' else 'Latn';buf.language='und';hb.shape(hf,buf)
        segments.append([{'font':labels[i],'glyph':g.codepoint,'advance':p.x_advance*20/face.upem,'x_offset':p.x_offset*20/face.upem,'y_offset':p.y_offset*20/face.upem,'cluster':offsets[i+g.cluster]} for g,p in zip(buf.glyph_infos,buf.glyph_positions)])
        i=end
    if direction=='rtl':segments.reverse()
    rows=[r for segment in segments for r in segment];pen=0;ink=[]
    for row in rows:
        if row['advance']>0:ink.extend([pen+row['x_offset'],pen+row['x_offset']+20])
        pen+=row['advance']
    manifest['cases'].append({'name':name,'text':text,'fallbacks':fallbacks,'named_default':named,'rows':rows,'advance':pen,'ink_extent':max(ink)-min(ink),'black_area':1200})
(HERE/'693-installed-oracle.json').write_text(json.dumps(manifest,indent=2,ensure_ascii=False)+'\n')
print('fontTools',version,'HarfBuzz',hb.version_string(),len(cases),'expected-run cases')
