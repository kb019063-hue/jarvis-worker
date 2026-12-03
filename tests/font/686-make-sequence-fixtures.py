#!/usr/bin/env python3
"""Independent fontTools coverage/metrics + HarfBuzz run oracle for named UVS matching."""
import hashlib
import json
from pathlib import Path
from fontTools import version
from fontTools.ttLib import TTFont
from fontTools.ttLib.tables._c_m_a_p import CmapSubtable
import uharfbuzz as hb

ROOT=Path(__file__).resolve().parents[2]
source=ROOT/'tests/wpt/fonts/Ahem.ttf'
manifest={'fonttools':version,'uharfbuzz':hb.__version__,'harfbuzz':hb.version_string(),
          'source_sha256':hashlib.sha256(source.read_bytes()).hexdigest(),'fonts':{},'cases':[]}
for label,ordinary,sentinel in [('plain',1,1),('variant',1,2),('default',3,3)]:
    font=TTFont(source,recalcTimestamp=False)
    old=font.getBestCmap();x,y,z,q,space=[old[ord(ch)] for ch in 'XYZQ ']
    upem=font['head'].unitsPerEm
    for glyph,(_,bearing) in list(font['hmtx'].metrics.items()):font['hmtx'].metrics[glyph]=(upem*ordinary,bearing)
    font['hmtx'].metrics[y]=(upem*2,0)
    font['hmtx'].metrics[z]=(upem*4,0)
    font['hmtx'].metrics[q]=(upem*sentinel,0)
    cmap={cp:x for cp in [0x41,0x58,0x59,0x5a,0x5d0,0x5d1,0x2764,0x1f600]}
    cmap.update({0x20:space,0x51:q})
    tables=[]
    for fmt,enc in [(4,1),(12,10)]:
        t=CmapSubtable.newSubtable(fmt);t.platformID,t.platEncID,t.language=3,enc,0
        t.cmap={cp:g for cp,g in cmap.items() if fmt==12 or cp<=0xffff};tables.append(t)
    if label!='plain':
        t=CmapSubtable.newSubtable(14);t.platformID,t.platEncID,t.language=0,5,0;t.cmap={}
        t.uvsDict={vs:[(cp,None if label=='default' else y) for cp in [0x58,0x5d0,0x2764,0x1f600]]+[(0x2603,z if label=='default' else y)] for vs in [0xfe0e,0xfe0f]}
        t.uvsDict[0xe0100]=[(0x58,None if label=='default' else y)]
        tables.append(t)
    font['cmap'].tables=tables
    family='Sequence'+label.title()+'686'
    for record in font['name'].names:
        if record.nameID in (1,4,6,16):record.string=family.encode(record.getEncoding())
        elif record.nameID in (2,17):record.string='Regular'.encode(record.getEncoding())
    path=Path(__file__).with_name('686-'+label+'.ttf');font.save(path,reorderTables=False)
    check=TTFont(path,recalcTimestamp=False,checkChecksums=2)
    assert check.getBestCmap()==cmap and 0x2603 not in check.getBestCmap()
    uvs=next((t.uvsDict for t in check['cmap'].tables if t.format==14),{})
    manifest['fonts'][label]={'sha256':hashlib.sha256(path.read_bytes()).hexdigest(),'bytes':path.stat().st_size,'family':check['name'].getDebugName(16),
                            'units_per_em':upem,'sentinel_at_20px':check['hmtx'][q][0]*20/upem,
                            'uvs':{f'{vs:X}':[(f'{cp:X}',g) for cp,g in rows] for vs,rows in uvs.items()}}

# Expected matching decisions are explicit CSS-font-list test contracts, not
# produced by the engine. HarfBuzz shapes only the independently chosen runs;
# it is NOT claimed to implement browser family fallback itself.
cases=[
 ('ordinary',['plain','variant'],'XXX',['plain']*3,[1,0,0],'ltr'),
 ('next-named',['plain','variant'],'X\ufe0fXX',['variant']*2+['plain']*2,[1,1,0],'ltr'),
 ('text-selector',['plain','variant'],'X\ufe0eXX',['variant']*2+['plain']*2,[1,1,0],'ltr'),
 ('reverse',['variant','plain'],'X\ufe0fXX',['variant']*4,[0,1,0],'ltr'),
 ('default-first',['default','variant'],'X\ufe0fXX',['default']*4,[0,0,1],'ltr'),
 ('third-not-needed',['plain','default','variant'],'X\ufe0fXX',['default']*2+['plain']*2,[1,0,1],'ltr'),
 ('heart',['plain','variant'],'\u2764\ufe0fXX',['variant']*2+['plain']*2,[1,1,0],'ltr'),
 ('supplementary-base',['plain','variant'],'\U0001f600\ufe0fXX',['variant']*2+['plain']*2,[1,1,0],'ltr'),
 ('uvs-only-base',['plain','variant'],'\u2603\ufe0fXX',['variant']*2+['plain']*2,[1,1,0],'ltr'),
 ('no-sequence',['plain','variant','default'],'Z\ufe0fXX',['plain']*4,[1,1,1],'ltr'),
 ('other-selector-no-selection',['plain','variant'],'X\U000e0100XX',['plain']*4,[1,0,0],'ltr'),
 ('other-selector-in-first',['variant','plain'],'X\U000e0100XX',['variant']*4,[0,1,0],'ltr'),
 ('repeated-selector',['plain','variant'],'X\ufe0f\ufe0fXX',['variant']*3+['plain']*2,[1,1,0],'ltr'),
 ('rtl',['plain','variant'],'\u05d0\u05d0\ufe0f\u05d1',['plain','variant','variant','plain'],[1,1,0],'rtl'),
]
for name,families,text,labels,loads,direction in cases:
    cps=list(map(ord,text));assert len(cps)==len(labels)
    offsets=[];offset=0
    for ch in text:offsets.append(offset);offset+=len(ch.encode())
    segments=[];i=0
    while i<len(cps):
        end=i+1
        while end<len(cps) and labels[end]==labels[i]:end+=1
        font_path=Path(__file__).with_name('686-'+labels[i]+'.ttf')
        face=hb.Face(font_path.read_bytes());hf=hb.Font(face);hf.scale=(face.upem,face.upem)
        buf=hb.Buffer();buf.add_codepoints(cps[i:end]);buf.direction=direction;buf.script='Hebr' if direction=='rtl' else 'Latn';buf.language='und';hb.shape(hf,buf)
        rows=[{'font':labels[i],'glyph':g.codepoint,'advance':p.x_advance*20/face.upem,'x_offset':p.x_offset*20/face.upem,
               'y_offset':p.y_offset*20/face.upem,'cluster':offsets[i+g.cluster]} for g,p in zip(buf.glyph_infos,buf.glyph_positions)]
        segments.append(rows);i=end
    if direction=='rtl':segments.reverse()
    rows=[r for segment in segments for r in segment]
    # Known Ahem squares: exclude independently identified blank spaces.
    pen=0;ink=[]
    for row in rows:
        if row['glyph']!=3:ink.extend([pen+row['x_offset'],pen+row['x_offset']+20])
        pen+=row['advance']
    manifest['cases'].append({'name':name,'families':families,'text':text,'loads':loads,'direction':direction,'rows':rows,
                              'advance':pen,'ink_extent':max(ink)-min(ink),'black_area':1200})
Path(__file__).with_name('686-sequence-oracle.json').write_text(json.dumps(manifest,indent=2,ensure_ascii=False)+'\n')
print(json.dumps(manifest,indent=2))
