#!/usr/bin/env python3
"""Unicode17 property/fontTools/HarfBuzz witnesses for Cyrillic repertoire."""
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
node=subprocess.run(['node','-e',r'''const rows=[];for(let c=0;c<=0x10ffff;c++){const s=String.fromCodePoint(c);if(/\p{Script=Cyrillic}/u.test(s))rows.push({cp:c,mark:/\p{Mark}/u.test(s)});}console.log(JSON.stringify({node:process.version,unicode:process.versions.unicode,rows}));'''],text=True,capture_output=True,check=True)
properties=json.loads(node.stdout);assert properties['unicode']=='17.0'
all_cyrillic=properties['rows'];extensions=all_cyrillic
assert all(script(r['cp'])=='Cyrl' for r in all_cyrillic) # independent fontTools script data
assert len(extensions)==508
ranges=[]
for row in extensions:
    cp=row['cp']
    if ranges and ranges[-1][1]+1==cp:ranges[-1][1]=cp
    else:ranges.append([cp,cp])
assert len(ranges)==10
neighbors=sorted({cp for lo,hi in ranges for cp in (lo-1,hi+1)})
assert all(script(cp)!='Cyrl' for cp in neighbors)
base_cps={0x3e2,0x3b1,0x41,0x42,0x51,0x58,0x410}
extra_marks={0x485,0x486,*range(0xfe20,0xfe2e),0x301,0x20dd,0x34f,0x200c,0x200d,0xfe0f,0xe0100,0x1f3fb}
manifest={'fonttools':version,'uharfbuzz':hb.__version__,'harfbuzz':hb.version_string(),'node':properties['node'],'unicode':properties['unicode'],
          'source_sha256':hashlib.sha256(source.read_bytes()).hexdigest(),'all_cyrillic':all_cyrillic,'extensions':extensions,'extension_ranges':ranges,'non_cyrillic_neighbors':neighbors,'fonts':{},'cases':[]}
for label in ['base','whole','features']:
    f=TTFont(source,recalcTimestamp=False);old=f.getBestCmap();x,y,z,space=[old[ord(c)] for c in 'XYZ '];upem=f['head'].unitsPerEm
    for name,(_,bearing) in list(f['hmtx'].metrics.items()):f['hmtx'].metrics[name]=(upem,bearing)
    f['hmtx'].metrics[y]=(upem*2,0);f['hmtx'].metrics[z]=(upem*3,0)
    mapping={cp:x if label=='base' else y for cp in base_cps};mapping[ord('X')]=x;mapping[0x20]=space
    if label!='base':
        order=f.getGlyphOrder()[:]
        for name,width,height,advance in [('mark796',200,200,0),('altmark796',400,200,0),('extension796',1000,1000,1000),('alt796',1500,1000,3000)]:
            pen=TTGlyphPen(None);pen.moveTo((0,0));pen.lineTo((width,0));pen.lineTo((width,height));pen.lineTo((0,height));pen.closePath()
            f['glyf'][name]=pen.glyph();f['hmtx'].metrics[name]=(advance,0);order.append(name)
        f.setGlyphOrder(order)
        for r in extensions:
            if r['cp']!=0x410:mapping[r['cp']]='mark796' if r['mark'] else 'extension796'
        mapping.update({cp:'mark796' for cp in extra_marks})
        mapping.update({cp:'extension796' for cp in neighbors if cp not in extra_marks})
        feature='''languagesystem DFLT dflt; languagesystem latn dflt; languagesystem cyrl dflt;
markClass mark796 <anchor 0 0> @TOP; markClass altmark796 <anchor 0 0> @TOP;
feature mark { pos base '''+y+''' <anchor 500 1000> mark @TOP; pos base alt796 <anchor 500 1000> mark @TOP; } mark;
feature mkmk { pos mark mark796 <anchor 0 300> mark @TOP; pos mark altmark796 <anchor 0 300> mark @TOP; } mkmk;'''
        if label=='features':feature+='''feature ccmp { script cyrl; language dflt; sub extension796 by alt796; sub mark796 by altmark796; sub '''+y+''' by alt796; } ccmp;'''
        addOpenTypeFeaturesFromString(f,feature)
    tables=[]
    for fmt,enc in [(4,1),(12,10)]:
        t=CmapSubtable.newSubtable(fmt);t.platformID,t.platEncID,t.language=3,enc,0;t.cmap={cp:g for cp,g in mapping.items() if fmt==12 or cp<=0xffff};tables.append(t)
    f['cmap'].tables=tables
    for r in f['name'].names:
        if r.nameID in (1,4,6,16):r.string=('CyrillicExtension'+label.title()+'796').encode(r.getEncoding())
    path=HERE/f'796-{label}.ttf';f.save(path,reorderTables=False)
    check=TTFont(path,recalcTimestamp=False,checkChecksums=2);assert check.getBestCmap()==mapping
    manifest['fonts'][label]={'sha256':hashlib.sha256(path.read_bytes()).hexdigest(),'cmap':{f'{cp:X}':check.getGlyphID(g) for cp,g in mapping.items()},'sentinel':check['hmtx'][mapping[ord('Q')]][0]*20/upem}
contracts=[]
for r in extensions:
    cp=r['cp'];text='\u0410'+chr(cp)+'X'
    # Every Cyrillic scalar must select cyrl-only features even next to Latin.
    contracts.append(('feature-'+f'{cp:X}',text,'features','features',[],True))
    if r['mark']:
        contracts.append(('latin-edge-'+f'{cp:X}','A'+chr(cp)+'X','features','features',[],True))
        for mode in ['named','installed']:
            contracts.append((mode+'-'+f'{cp:X}',text,'whole','base,whole' if mode=='named' else 'base,trap',['whole'] if mode=='installed' else [],False))
for cp in neighbors:
    contracts.append(('boundary-'+f'{cp:X}','A'+chr(cp)+'X','features','features',[],False))
contracts += [('ordinary','XXX','base','base,whole',[],False),
              ('latin-inherited','A\u0301X','features','features',[],False),
              ('basic-cyrillic','\u0410\u0301X','features','features',[],True),
              ('greek-inherited','\u03b1\u0301X','features','features',[],False)]
# FE20..FE2D and 0485..0486 really are Inherited; test both strong contexts.
for cp in [0x485,0x486,*range(0xfe20,0xfe2e)]:
    assert script(cp)=='Zinh'
    for prefix,starter,active in [('latin','A',False),('cyrillic','\u0410',True)]:
        contracts.append((prefix+'-inherited-'+f'{cp:X}',starter+chr(cp)+'X','features','features',[],active))
for name,text,label,families,paths,active in contracts:
    # Explicit CSS contracts choose fonts; HB shapes the independent script
    # runs. No reference decision comes from Litebird's current itemizer.
    offsets=[];off=0
    for ch in text:offsets.append(off);off+=len(ch.encode())
    if label=='base':runs=[('base',text,0,'Latn')]
    elif label=='features':
        if name.startswith('latin-edge-'):
            runs=[('features',text[:1],0,'Latn'),('features',text[1:2],1,'Cyrl'),('features',text[2:],2,'Latn')]
        else:runs=[('features',text[:2],0,'Cyrl' if active else 'Latn'),('features',text[2:],2,'Latn')]
    else:runs=[('whole',text[:2],0,'Cyrl'),('base',text[2:],2,'Latn')]
    rows=[];pixels=set();pen=0
    for face_label,chosen,start,sc in runs:
        face=hb.Face((HERE/f'796-{face_label}.ttf').read_bytes());hf=hb.Font(face);hf.scale=(face.upem,face.upem)
        b=hb.Buffer();b.add_codepoints(list(map(ord,chosen)));b.direction='ltr';b.script=sc;b.language='und';hb.shape(hf,b)
        font=TTFont(HERE/f'796-{face_label}.ttf')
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
(HERE/'796-cyrillic-script-oracle.json').write_text(json.dumps(manifest,indent=2,ensure_ascii=False)+'\n')
print('fontTools',version,'HarfBuzz',hb.version_string(),'Unicode',properties['unicode'],len(extensions),'characters,',len(manifest['cases']),'expected runs')
