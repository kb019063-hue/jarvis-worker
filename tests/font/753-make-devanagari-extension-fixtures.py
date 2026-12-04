#!/usr/bin/env python3
"""Unicode17 property/fontTools/HarfBuzz witnesses for Devanagari extensions."""
import hashlib
import json
from pathlib import Path
import subprocess
from fontTools import version
from fontTools.unicodedata import script
from fontTools.ttLib import TTFont
from fontTools.ttLib.tables._c_m_a_p import CmapSubtable
from fontTools.pens.ttGlyphPen import TTGlyphPen
from fontTools.feaLib.builder import addOpenTypeFeaturesFromString
import uharfbuzz as hb

HERE=Path(__file__).resolve().parent
source=HERE.parent/'wpt/fonts/Ahem.ttf'
# Exhaust the Unicode17 Script property, not an engine table or block-name list.
node=subprocess.run(['node','-e',r'''const rows=[];for(let c=0;c<=0x10ffff;c++){const s=String.fromCodePoint(c);if(/\p{Script=Devanagari}/u.test(s))rows.push({cp:c,mark:/\p{Mark}/u.test(s)});}console.log(JSON.stringify({node:process.version,unicode:process.versions.unicode,rows}));'''],text=True,capture_output=True,check=True)
properties=json.loads(node.stdout);assert properties['unicode']=='17.0'
all_deva=properties['rows'];extensions=[r for r in all_deva if r['cp']>0x97f]
assert all(script(r['cp'])=='Deva' for r in all_deva) # independent fontTools script data
assert len(extensions)==42
base_cps={0x915,0x41,0x42,0x51,0x58,0x3b1,0x410}
extra_marks={0x301,0x951,0x20dd,0x34f,0x200c,0x200d,0xfe0f,0xe0100,0x1f3fb}
manifest={'fonttools':version,'uharfbuzz':hb.__version__,'harfbuzz':hb.version_string(),'node':properties['node'],'unicode':properties['unicode'],
          'source_sha256':hashlib.sha256(source.read_bytes()).hexdigest(),'all_devanagari':all_deva,'extensions':extensions,'fonts':{},'cases':[]}
for label in ['base','whole','features']:
    f=TTFont(source,recalcTimestamp=False);old=f.getBestCmap();x,y,z,space=[old[ord(c)] for c in 'XYZ '];upem=f['head'].unitsPerEm
    for name,(_,bearing) in list(f['hmtx'].metrics.items()):f['hmtx'].metrics[name]=(upem,bearing)
    f['hmtx'].metrics[y]=(upem*2,0);f['hmtx'].metrics[z]=(upem*3,0)
    mapping={cp:x if label=='base' else y for cp in base_cps};mapping[ord('X')]=x;mapping[0x20]=space
    if label!='base':
        order=f.getGlyphOrder()[:]
        for name,width,height,advance in [('mark753',200,200,0),('altmark753',400,200,0),('extension753',1000,1000,1000),('alt753',1500,1000,3000)]:
            pen=TTGlyphPen(None);pen.moveTo((0,0));pen.lineTo((width,0));pen.lineTo((width,height));pen.lineTo((0,height));pen.closePath()
            f['glyf'][name]=pen.glyph();f['hmtx'].metrics[name]=(advance,0);order.append(name)
        f.setGlyphOrder(order)
        for r in extensions:mapping[r['cp']]='mark753' if r['mark'] else 'extension753'
        mapping.update({cp:'mark753' for cp in extra_marks})
        feature='''languagesystem DFLT dflt; languagesystem latn dflt; languagesystem dev2 dflt; languagesystem deva dflt;
markClass mark753 <anchor 0 0> @TOP; markClass altmark753 <anchor 0 0> @TOP;
feature mark { pos base '''+y+''' <anchor 500 1000> mark @TOP; } mark;
feature mkmk { pos mark mark753 <anchor 0 300> mark @TOP; pos mark altmark753 <anchor 0 300> mark @TOP; } mkmk;'''
        if label=='features':feature+='''feature ccmp { script dev2; language dflt; sub extension753 by alt753; sub mark753 by altmark753; } ccmp;'''
        addOpenTypeFeaturesFromString(f,feature)
    tables=[]
    for fmt,enc in [(4,1),(12,10)]:
        t=CmapSubtable.newSubtable(fmt);t.platformID,t.platEncID,t.language=3,enc,0;t.cmap={cp:g for cp,g in mapping.items() if fmt==12 or cp<=0xffff};tables.append(t)
    f['cmap'].tables=tables
    for r in f['name'].names:
        if r.nameID in (1,4,6,16):r.string=('DevanagariExtension'+label.title()+'753').encode(r.getEncoding())
    path=HERE/f'753-{label}.ttf';f.save(path,reorderTables=False)
    check=TTFont(path,recalcTimestamp=False,checkChecksums=2);assert check.getBestCmap()==mapping
    manifest['fonts'][label]={'sha256':hashlib.sha256(path.read_bytes()).hexdigest(),'cmap':{f'{cp:X}':check.getGlyphID(g) for cp,g in mapping.items()},'sentinel':check['hmtx'][mapping[ord('Q')]][0]*20/upem}
contracts=[]
for r in extensions:
    cp=r['cp'];text='\u0915'+chr(cp)+'X'
    # Every extension must select dev2-only features even next to Latin.
    contracts.append(('feature-'+f'{cp:X}',text,'features','features',[],True))
    if r['mark']:
        for mode in ['named','installed']:
            contracts.append((mode+'-'+f'{cp:X}',text,'whole','base,whole' if mode=='named' else 'base,trap',['whole'] if mode=='installed' else [],False))
contracts += [('ordinary','XXX','base','base,whole',[],False),
              ('latin-inherited','A\u0951X','features','features',[],False),
              ('basic-devanagari','\u0915\u0951X','features','features',[],True)]
for name,text,label,families,paths,active in contracts:
    # Explicit CSS contracts choose fonts; HB shapes the independent script
    # runs. No reference decision comes from Litebird's current itemizer.
    offsets=[];off=0
    for ch in text:offsets.append(off);off+=len(ch.encode())
    if label=='base':runs=[('base',text,0,'Latn')]
    elif label=='features':runs=[('features',text[:2],0,'Deva' if active else 'Latn'),('features',text[2:],2,'Latn')]
    else:runs=[('whole',text[:2],0,'Deva'),('base',text[2:],2,'Latn')]
    rows=[];pixels=set();pen=0
    for face_label,chosen,start,sc in runs:
        face=hb.Face((HERE/f'753-{face_label}.ttf').read_bytes());hf=hb.Font(face);hf.scale=(face.upem,face.upem)
        b=hb.Buffer();b.add_codepoints(list(map(ord,chosen)));b.direction='ltr';b.script=sc;b.language='und';hb.shape(hf,b)
        font=TTFont(HERE/f'753-{face_label}.ttf')
        for g,p in zip(b.glyph_infos,b.glyph_positions):
            glyph=font['glyf'][font.getGlyphName(g.codepoint)]
            adv=p.x_advance*20/face.upem;xo=p.x_offset*20/face.upem;yo=p.y_offset*20/face.upem
            rows.append({'font':face_label,'glyph':g.codepoint,'advance':adv,'x_offset':xo,'y_offset':yo,'cluster':offsets[start+g.cluster]})
            if glyph.numberOfContours:
                l,r=[round(pen+xo+v*20/face.upem) for v in (glyph.xMin,glyph.xMax)]
                bot,top=[round(yo+v*20/face.upem) for v in (glyph.yMin,glyph.yMax)]
                pixels.update((x,y) for x in range(l,r) for y in range(bot,top))
            pen+=adv
    manifest['cases'].append({'name':name,'text':text,'families':families,'installed':paths,'direction':'ltr','feature_active':active,'rows':rows,'advance':pen,
        'ink_extent':max(x for x,y in pixels)-min(x for x,y in pixels)+1,'black_area':len(pixels)})
(HERE/'753-devanagari-extension-oracle.json').write_text(json.dumps(manifest,indent=2,ensure_ascii=False)+'\n')
print('fontTools',version,'HarfBuzz',hb.version_string(),'Unicode',properties['unicode'],len(extensions),'extensions,',len(manifest['cases']),'expected runs')
