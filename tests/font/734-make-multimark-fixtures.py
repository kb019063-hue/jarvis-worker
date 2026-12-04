#!/usr/bin/env python3
"""Independent Unicode/fontTools/HarfBuzz isolated multi-mark matching oracle."""
import hashlib
import itertools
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
inventory=set()
for cp in range(0x110000):
    nfd=ud.normalize('NFD',chr(cp))
    if not 3<=len(nfd)<=5 or ud.normalize('NFC',chr(cp))!=chr(cp):continue
    if ud.combining(nfd[0]) or ud.category(nfd[0]).startswith('M'):continue
    if not all(ud.combining(c) for c in nfd[1:]):continue
    # Permute only canonically equivalent orders; equal CCC order matters.
    for marks in set(itertools.permutations(nfd[1:])):
        text=nfd[0]+''.join(marks)
        for variant in [text,text.replace('\u0301','\u0341').replace('\u0300','\u0340')]:
            if ud.normalize('NFC',variant)==chr(cp):inventory.add((tuple(map(ord,variant)),cp))
inventory=sorted(inventory)
base_cps={seq[0] for seq,cp in inventory}|{ord(c) for c in 'ABXQ'}|{0x3b1,0x5d0,0x1f600}
mark_cps={0x301,0x30a,0x323,0x341,0x340,0x344,0x308,0x342,0x345,0x5b0,0x5b1,0x1d165}
manifest={'fonttools':version,'unicode':ud.unidata_version,'uharfbuzz':hb.__version__,'harfbuzz':hb.version_string(),
          'source_sha256':hashlib.sha256(source.read_bytes()).hexdigest(),'fonts':{},'inventory':inventory,'cases':[]}
for label in ['base','partial','whole','composite']:
    f=TTFont(source,recalcTimestamp=False);old=f.getBestCmap();x,y,z,space=[old[ord(c)] for c in 'XYZ ']
    upem=f['head'].unitsPerEm
    for name,(_,bearing) in list(f['hmtx'].metrics.items()):f['hmtx'].metrics[name]=(upem,bearing)
    f['hmtx'].metrics[y]=(upem*2,0);f['hmtx'].metrics[z]=(upem*3,0)
    mapping={0x20:space,ord('X'):x,ord('Q'):x if label=='base' else z if label=='composite' else y}
    if label!='composite':mapping.update({cp:x if label=='base' else y for cp in base_cps})
    if label in ['partial','whole']:
        order=f.getGlyphOrder()[:]
        for name in ['markTop734','markLow734']:
            pen=TTGlyphPen(None);pen.moveTo((0,0));pen.lineTo((200,0));pen.lineTo((200,200));pen.lineTo((0,200));pen.closePath()
            f['glyf'][name]=pen.glyph();f['hmtx'].metrics[name]=(0,0);order.append(name)
        f.setGlyphOrder(order)
        for cp in mark_cps if label=='whole' else {0x301,0x30a}:
            mapping[cp]='markLow734' if ud.combining(chr(cp))<230 else 'markTop734'
        addOpenTypeFeaturesFromString(f,'''languagesystem DFLT dflt; languagesystem latn dflt; languagesystem grek dflt; languagesystem hebr dflt;
markClass markTop734 <anchor 0 0> @TOP; markClass markLow734 <anchor 0 0> @LOW;
feature mark { pos base '''+y+''' <anchor 500 1000> mark @TOP <anchor 1000 -400> mark @LOW; } mark;
feature mkmk { pos mark markTop734 <anchor 0 300> mark @TOP; pos mark markLow734 <anchor 300 0> mark @LOW; } mkmk;''')
    if label=='composite':mapping.update({cp:z for seq,cp in inventory})
    tables=[]
    for fmt,enc in [(4,1),(12,10)]:
        t=CmapSubtable.newSubtable(fmt);t.platformID,t.platEncID,t.language=3,enc,0;t.cmap={cp:g for cp,g in mapping.items() if fmt==12 or cp<=0xffff};tables.append(t)
    f['cmap'].tables=tables
    for r in f['name'].names:
        if r.nameID in (1,4,6,16):r.string=('MultiMark'+label.title()+'734').encode(r.getEncoding())
    path=HERE/f'734-{label}.ttf';f.save(path,reorderTables=False)
    check=TTFont(path,recalcTimestamp=False,checkChecksums=2);assert check.getBestCmap()==mapping
    manifest['fonts'][label]={'sha256':hashlib.sha256(path.read_bytes()).hexdigest(),'sentinel':check['hmtx'][mapping[ord('Q')]][0]*20/upem,
                            'cmap':{f'{cp:X}':check.getGlyphID(g) for cp,g in mapping.items()}}
contracts=[
    ('ordinary','XXX','base','base,whole,composite',False),
    ('two-marks','B\u030a\u0323XX','whole','base,whole',False),
    ('three-marks','B\u030a\u0323\u0301XX','whole','base,whole',False),
    ('noncomposing','A\u0301\u030aXX','whole','base,whole',False),
    ('single-nfc','A\u030a\u0301XX','composite','base,composite',True),
    ('reordering','A\u0302\u0323XX','composite','base,composite',True),
    ('alias','A\u030a\u0341XX','composite','base,composite',True),
    ('greek','\u03b1\u0313\u0300\u0345XX','composite','base,composite',True),
    ('supplementary-base','\U0001f600\u030a\u0323XX','whole','base,whole',False),
    ('supplementary-mark','B\U0001d165\u0323XX','whole','base,whole',False),
    ('hebrew','\u05d0\u05b0\u05b1\u05d0\u05d0','whole','base,whole',False),
    ('skip-partial','B\u030a\u0323XX','whole','base,partial,whole',False),
    ('named-before-installed','A\u030a\u0301XX','whole','base,whole',False),
    ('canonical-before-literal','A\u030a\u0301XX','composite','base,composite,whole',True),
]
for mode in ['named','installed']:
    for name,text,label,families,canonical in contracts:
        direction='rtl' if name=='hebrew' else 'ltr'
        if mode=='installed' and name in ['named-before-installed','canonical-before-literal']:continue
        n=len(text)-2 if name!='ordinary' else 0
        runs=[('base',text,0)] if name=='ordinary' else [(label,ud.normalize('NFC',text[:n]) if canonical else text[:n],0),('base',text[n:],len(text[:n].encode()))]
        offsets=[];off=0
        for ch in text:offsets.append(off);off+=len(ch.encode())
        rows=[];pixels=set();pen=0
        for face_label,chosen,byte in (list(reversed(runs)) if direction=='rtl' else runs):
            face=hb.Face((HERE/f'734-{face_label}.ttf').read_bytes());hf=hb.Font(face);hf.scale=(face.upem,face.upem)
            b=hb.Buffer();b.add_codepoints(list(map(ord,chosen)));b.direction=direction;b.script='Hebr' if name=='hebrew' else 'Grek' if name=='greek' else 'Latn';b.language='und';hb.shape(hf,b)
            font=TTFont(HERE/f'734-{face_label}.ttf')
            for g,p in zip(b.glyph_infos,b.glyph_positions):
                glyph=font['glyf'][font.getGlyphName(g.codepoint)]
                adv=p.x_advance*20/face.upem;xo=p.x_offset*20/face.upem;yo=p.y_offset*20/face.upem
                rows.append({'font':face_label,'glyph':g.codepoint,'advance':adv,'x_offset':xo,'y_offset':yo,'cluster':byte if canonical and byte==0 else offsets[(0 if byte==0 else n)+g.cluster]})
                # All fixture outlines are integer-pixel axis-aligned rectangles.
                if glyph.numberOfContours:
                    l,r=[round(pen+xo+v*20/face.upem) for v in (glyph.xMin,glyph.xMax)]
                    bottom,top=[round(yo+v*20/face.upem) for v in (glyph.yMin,glyph.yMax)]
                    pixels.update((x,y) for x in range(l,r) for y in range(bottom,top))
                pen+=adv
        manifest['cases'].append({'name':mode+'-'+name,'mode':mode,'text':text,'families':families if mode=='named' else 'base,trap',
            'direction':direction,'installed':[label] if mode=='installed' and n else ['composite'] if name=='named-before-installed' else [],'canonical':canonical,'unit_length':n,'rows':rows,
            'ink_extent':max(x for x,y in pixels)-min(x for x,y in pixels)+1,'black_area':len(pixels)})
(HERE/'734-multimark-oracle.json').write_text(json.dumps(manifest,indent=2,ensure_ascii=False)+'\n')
print('fontTools',version,'Unicode',ud.unidata_version,'HarfBuzz',hb.version_string(),len(inventory),'canonical multi-mark sequences,',len(manifest['cases']),'expected runs')
