#!/usr/bin/env python3
"""fontTools/Unicode NFC/HarfBuzz oracle for named two-codepoint clusters."""
import hashlib
import json
from pathlib import Path
import unicodedata as ud
from fontTools import version
from fontTools.ttLib import TTFont
from fontTools.ttLib.tables._c_m_a_p import CmapSubtable
from fontTools.pens.ttGlyphPen import TTGlyphPen
from fontTools.feaLib.builder import addOpenTypeFeaturesFromString
import uharfbuzz as hb

HERE=Path(__file__).resolve().parent
source=HERE.parent/'wpt/fonts/Ahem.ttf'
manifest={'fonttools':version,'uharfbuzz':hb.__version__,'harfbuzz':hb.version_string(),'unicode':ud.unidata_version,
          'source_sha256':hashlib.sha256(source.read_bytes()).hexdigest(),'fonts':{},'cases':[]}
base_cps=[ord('A'),ord('B'),0x03b1,0x05d0,0x1f600]
marks=[0x030a,0x0301,0x05b0,0x1d165]
for label in ['base','whole','composite']:
    f=TTFont(source,recalcTimestamp=False);old=f.getBestCmap();x,y,z,space=[old[ord(c)] for c in 'XYZ ']
    upem=f['head'].unitsPerEm
    for name,(_,bearing) in list(f['hmtx'].metrics.items()):f['hmtx'].metrics[name]=(upem,bearing)
    f['hmtx'].metrics[y]=(upem*2,0);f['hmtx'].metrics[z]=(upem*3,0)
    mapping={ord('X'):x,ord('Q'):x if label=='base' else y if label=='whole' else z,0x20:space}
    if label!='composite':mapping.update({cp:x if label=='base' else y for cp in base_cps})
    if label=='whole':
        pen=TTGlyphPen(None);pen.moveTo((0,0));pen.lineTo((200,0));pen.lineTo((200,200));pen.lineTo((0,200));pen.closePath()
        order=f.getGlyphOrder()[:]
        f['glyf']['mark707']=pen.glyph();f['hmtx'].metrics['mark707']=(0,0);f.setGlyphOrder(order+['mark707'])
        mapping.update({cp:'mark707' for cp in marks});mapping[0xc5]=y
    if label=='composite':mapping.update({0xc5:z,0x1fa:z,0x3ac:z})
    tables=[]
    for fmt,enc in [(4,1),(12,10)]:
        t=CmapSubtable.newSubtable(fmt);t.platformID,t.platEncID,t.language=3,enc,0
        t.cmap={cp:g for cp,g in mapping.items() if fmt==12 or cp<=0xffff};tables.append(t)
    f['cmap'].tables=tables
    if label=='whole':
        addOpenTypeFeaturesFromString(f,'languagesystem DFLT dflt; languagesystem latn dflt; languagesystem grek dflt; languagesystem hebr dflt; markClass mark707 <anchor 0 0> @TOP; feature mark { pos base '+y+' <anchor 500 1000> mark @TOP; } mark;')
    for r in f['name'].names:
        if r.nameID in (1,4,6,16):r.string=('Combining'+label.title()+'707').encode(r.getEncoding())
    path=HERE/('707-'+label+'.ttf');f.save(path,reorderTables=False)
    check=TTFont(path,recalcTimestamp=False,checkChecksums=2);assert check.getBestCmap()==mapping
    manifest['fonts'][label]={'sha256':hashlib.sha256(path.read_bytes()).hexdigest(),'bytes':path.stat().st_size,
                            'cmap':{f'{cp:X}':check.getGlyphID(g) for cp,g in mapping.items()},
                            'sentinel':check['hmtx'][mapping[ord('Q')]][0]*20/upem}

# Explicit CSS matching contracts: HarfBuzz independently shapes the chosen
# runs; it does not implement the CSS family-list matcher.
cases=[
 ('ordinary',['base','whole','composite'],'XXX',['base']*3,'ltr'),
 ('later-whole',['base','whole'],'A\u030aXX',['whole']*2+['base']*2,'ltr'),
 ('later-composite',['base','composite'],'A\u030aXX',['composite']*2+['base']*2,'ltr'),
 ('first-whole',['whole','composite'],'A\u030aXX',['whole']*4,'ltr'),
 ('first-composite',['composite','whole'],'A\u030aXX',['composite']*4,'ltr'),
 ('composite-before-whole',['base','composite','whole'],'A\u030aXX',['composite']*2+['base']*2,'ltr'),
 ('whole-before-composite',['base','whole','composite'],'A\u030aXX',['whole']*2+['base']*2,'ltr'),
 ('acute-whole',['base','whole'],'A\u0301XX',['whole']*2+['base']*2,'ltr'),
 ('nested-canonical',['base','composite'],'\u00c5\u0301XX',['composite']*2+['base']*2,'ltr'),
 ('greek-composite',['base','composite'],'\u03b1\u0301XX',['composite']*2+['base']*2,'ltr'),
 ('greek-whole',['base','whole'],'\u03b1\u0301XX',['whole']*2+['base']*2,'ltr'),
 ('supplementary-base',['base','whole'],'\U0001f600\u0301XX',['whole']*2+['base']*2,'ltr'),
 ('supplementary-mark',['base','whole'],'A\U0001d165XX',['whole']*2+['base']*2,'ltr'),
 ('rtl-mark',['base','whole'],'\u05d0\u05b0\u05d0\u05d0',['whole']*2+['base']*2,'rtl'),
]
for name,families,text,labels,direction in cases:
    cps=list(map(ord,text));offsets=[];offset=0
    for ch in text:offsets.append(offset);offset+=len(ch.encode())
    assert len(cps)==len(labels)
    segments=[];i=0
    while i<len(cps):
        end=i+1
        while end<len(cps) and labels[end]==labels[i]:end+=1
        face=hb.Face((HERE/('707-'+labels[i]+'.ttf')).read_bytes());hf=hb.Font(face);hf.scale=(face.upem,face.upem)
        b=hb.Buffer();b.add_codepoints(cps[i:end]);b.direction=direction;b.script='Hebr' if direction=='rtl' else 'Grek' if name.startswith('greek') else 'Latn';b.language='und';hb.shape(hf,b)
        segments.append([{'font':labels[i],'glyph':g.codepoint,'advance':p.x_advance*20/face.upem,'x_offset':p.x_offset*20/face.upem,'y_offset':p.y_offset*20/face.upem,'cluster':offsets[i+g.cluster]} for g,p in zip(b.glyph_infos,b.glyph_positions)])
        i=end
    if direction=='rtl':segments.reverse()
    rows=[r for segment in segments for r in segment];pen=0;ink=[];area=0
    for row in rows:
        mark=row['advance']==0
        ink.extend([pen+row['x_offset'],pen+row['x_offset']+(4 if mark else 20)])
        area+=16 if mark else 400;pen+=row['advance']
    pair=text[:2];nfc=ud.normalize('NFC',pair)
    manifest['cases'].append({'name':name,'families':families,'text':text,'nfc':[ord(c) for c in nfc],
                              'rows':rows,'advance':pen,'ink_extent':max(ink)-min(ink),'black_area':area})
(HERE/'707-combining-oracle.json').write_text(json.dumps(manifest,indent=2,ensure_ascii=False)+'\n')
print('fontTools',version,'Unicode',ud.unidata_version,'HarfBuzz',hb.version_string(),len(cases),'expected-run cases')
