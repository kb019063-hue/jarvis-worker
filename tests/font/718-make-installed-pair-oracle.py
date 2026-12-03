#!/usr/bin/env python3
"""Independent fontTools/NFC/HarfBuzz runs for installed isolated pairs.

Expected face decisions are explicit policy contracts; HarfBuzz shapes those
runs, not CSS matching. Reuse attributed Ahem derivatives from Phase 707.
"""
import hashlib
import json
from pathlib import Path
import unicodedata as ud
from fontTools import version
from fontTools.ttLib import TTFont
import uharfbuzz as hb

HERE=Path(__file__).resolve().parent
f=TTFont(HERE/'707-whole.ttf',recalcTimestamp=False)
old=f.getBestCmap();base,mark,space=old[ord('A')],old[0x301],old[0x20]
mapping={0x20:space,ord('X'):old[ord('X')],ord('Q'):base,0xe001:base,0xe004:base,0x301:mark}
f['hmtx'].metrics[base]=(f['head'].unitsPerEm*4,0)
for t in f['cmap'].tables:
    t.ensureDecompiled()
    if t.format in (4,12):t.cmap=mapping.copy()
for r in f['name'].names:
    if r.nameID in (1,4,6,16):r.string='InstalledPairSecond718'.encode(r.getEncoding())
second=HERE/'718-second.ttf';f.save(second,reorderTables=False)
paths={label:HERE/('707-'+label+'.ttf') for label in ['base','whole','composite']}
paths['second']=second
manifest={'fonttools':version,'uharfbuzz':hb.__version__,'harfbuzz':hb.version_string(),
          'unicode':ud.unidata_version,'fonts':{},'cases':[]}
for label,path in paths.items():
    font=TTFont(path,recalcTimestamp=False,checkChecksums=2);cmap=font.getBestCmap()
    if label=='second':assert cmap==mapping
    manifest['fonts'][label]={'path':path.name,'sha256':hashlib.sha256(path.read_bytes()).hexdigest(),
                             'sentinel':font['hmtx'][cmap[ord('Q')]][0]*20/font['head'].unitsPerEm,
                             'cmap':{f'{cp:X}':font.getGlyphID(g) for cp,g in cmap.items()}}
# name, text, expected per-codepoint faces, installed paths, named support, direction
cases=[
 ('ordinary','XXX',['base']*3,['whole'],'','ltr'),
 ('installed-whole','A\u030aXX',['whole']*2+['base']*2,['whole'],'','ltr'),
 ('loaded-miss','A\u030aXX',['whole']*2+['base']*2,['base','whole'],'','ltr'),
 ('installed-composite','A\u030aXX',['composite']*2+['base']*2,['composite','whole'],'','ltr'),
 ('whole-before-composite','A\u030aXX',['whole']*2+['base']*2,['whole','composite'],'','ltr'),
 ('named-composite-first','A\u030aXX',['composite']*2+['base']*2,['whole'],'composite','ltr'),
 ('named-whole-first','A\u030aXX',['whole']*2+['base']*2,['composite'],'whole','ltr'),
 ('acute','A\u0301XX',['whole']*2+['base']*2,['whole'],'','ltr'),
 ('nested-canonical','\u00c5\u0301XX',['composite']*2+['base']*2,['composite'],'','ltr'),
 ('greek-composite','\u03b1\u0301XX',['composite']*2+['base']*2,['composite'],'','ltr'),
 ('greek-whole','\u03b1\u0301XX',['whole']*2+['base']*2,['whole'],'','ltr'),
 ('supplementary-base','\U0001f600\u0301XX',['whole']*2+['base']*2,['whole'],'','ltr'),
 ('supplementary-mark','A\U0001d165XX',['whole']*2+['base']*2,['whole'],'','ltr'),
 ('rtl','\u05d0\u05b0\u05d0\u05d0',['whole']*2+['base']*2,['whole'],'','rtl'),
 ('growth','A\u0301\ue001\u0301A\u0301',['whole']*2+['second']*2+['whole']*2,['whole','second'],'','ltr'),
]
for name,text,labels,fallbacks,named,direction in cases:
    cps=list(map(ord,text));assert len(cps)==len(labels)
    offsets=[];offset=0
    for ch in text:offsets.append(offset);offset+=len(ch.encode())
    segments=[];i=0
    while i<len(cps):
        end=i+1
        while end<len(cps) and labels[end]==labels[i]:end+=1
        face=hb.Face(paths[labels[i]].read_bytes());hf=hb.Font(face);hf.scale=(face.upem,face.upem)
        b=hb.Buffer();b.add_codepoints(cps[i:end]);b.direction=direction;b.script='Hebr' if direction=='rtl' else 'Grek' if name.startswith('greek') else 'Latn';b.language='und';hb.shape(hf,b)
        segments.append([{'font':labels[i],'glyph':g.codepoint,'advance':p.x_advance*20/face.upem,
                          'x_offset':p.x_offset*20/face.upem,'y_offset':p.y_offset*20/face.upem,
                          'cluster':offsets[i+g.cluster]} for g,p in zip(b.glyph_infos,b.glyph_positions)])
        i=end
    if direction=='rtl':segments.reverse()
    rows=[r for seg in segments for r in seg];pen=0;ink=[];area=0
    for row in rows:
        mark=row['advance']==0
        ink.extend([pen+row['x_offset'],pen+row['x_offset']+(4 if mark else 20)])
        area+=16 if mark else 400;pen+=row['advance']
    manifest['cases'].append({'name':name,'text':text,'nfc':[ord(c) for c in ud.normalize('NFC',text[:2])],
                              'fallbacks':fallbacks,'named':named,'rows':rows,'advance':pen,
                              'ink_extent':max(ink)-min(ink),'black_area':area})
(HERE/'718-installed-pair-oracle.json').write_text(json.dumps(manifest,indent=2,ensure_ascii=False)+'\n')
print('fontTools',version,'Unicode',ud.unidata_version,'HarfBuzz',hb.version_string(),len(cases),'expected-run cases')
