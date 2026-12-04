#!/usr/bin/env python3
"""Unicode17 property/fontTools/HarfBuzz witnesses for Greek repertoire."""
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
node=subprocess.run(['node','-e',r'''const rows=[];for(let c=0;c<=0x10ffff;c++){const s=String.fromCodePoint(c);if(/\p{Script=Greek}/u.test(s))rows.push({cp:c,mark:/\p{Mark}/u.test(s)});}console.log(JSON.stringify({node:process.version,unicode:process.versions.unicode,rows}));'''],text=True,capture_output=True,check=True)
properties=json.loads(node.stdout);assert properties['unicode']=='17.0'
all_greek=properties['rows'];extensions=all_greek
assert all(script(r['cp'])=='Grek' for r in all_greek) # independent fontTools script data
assert len(extensions)==518
ranges=[]
for row in extensions:
    cp=row['cp']
    if ranges and ranges[-1][1]+1==cp:ranges[-1][1]=cp
    else:ranges.append([cp,cp])
assert len(ranges)==36
# Remaining non-Greek core scalars after Coptic was separated in Phase777.
negative=[]
for cp in list(range(0x370,0x400))+list(range(0x1f00,0x2000)):
    if script(cp) not in ('Grek','Copt'):negative.append(cp)
assert len(negative)==36
assert sum(script(cp)=='Zyyy' for cp in negative)==4
node_negative=subprocess.run(['node','-e',r'''const rows=[];for(const [lo,hi] of [[0x370,0x3ff],[0x1f00,0x1fff]])for(let cp=lo;cp<=hi;cp++){const ch=String.fromCodePoint(cp);if(!/\p{Script=Greek}/u.test(ch)&&!/\p{Script=Coptic}/u.test(ch))rows.push(cp);}console.log(JSON.stringify(rows));'''],text=True,capture_output=True,check=True)
assert json.loads(node_negative.stdout)==negative
base_cps={0x3e2,0x3b1,0x41,0x42,0x51,0x58,0x410}
extra_marks={0x301,0x20dd,0x34f,0x200c,0x200d,0xfe0f,0xe0100,0x1f3fb}
manifest={'fonttools':version,'uharfbuzz':hb.__version__,'harfbuzz':hb.version_string(),'node':properties['node'],'unicode':properties['unicode'],
          'source_sha256':hashlib.sha256(source.read_bytes()).hexdigest(),'all_greek':all_greek,'extensions':extensions,'extension_ranges':ranges,'non_greek_core':negative,'fonts':{},'cases':[]}
for label in ['base','whole','features']:
    f=TTFont(source,recalcTimestamp=False);old=f.getBestCmap();x,y,z,space=[old[ord(c)] for c in 'XYZ '];upem=f['head'].unitsPerEm
    for name,(_,bearing) in list(f['hmtx'].metrics.items()):f['hmtx'].metrics[name]=(upem,bearing)
    f['hmtx'].metrics[y]=(upem*2,0);f['hmtx'].metrics[z]=(upem*3,0)
    mapping={cp:x if label=='base' else y for cp in base_cps};mapping[ord('X')]=x;mapping[0x20]=space
    if label!='base':
        order=f.getGlyphOrder()[:]
        for name,width,height,advance in [('mark788',200,200,0),('altmark788',400,200,0),('extension788',1000,1000,1000),('alt788',1500,1000,3000)]:
            pen=TTGlyphPen(None);pen.moveTo((0,0));pen.lineTo((width,0));pen.lineTo((width,height));pen.lineTo((0,height));pen.closePath()
            f['glyf'][name]=pen.glyph();f['hmtx'].metrics[name]=(advance,0);order.append(name)
        f.setGlyphOrder(order)
        for r in extensions:
            if r['cp']!=0x3b1:mapping[r['cp']]='mark788' if r['mark'] else 'extension788'
        mapping.update({cp:'mark788' for cp in extra_marks})
        mapping.update({cp:'extension788' for cp in negative})
        feature='''languagesystem DFLT dflt; languagesystem latn dflt; languagesystem grek dflt;
markClass mark788 <anchor 0 0> @TOP; markClass altmark788 <anchor 0 0> @TOP;
feature mark { pos base '''+y+''' <anchor 500 1000> mark @TOP; pos base alt788 <anchor 500 1000> mark @TOP; } mark;
feature mkmk { pos mark mark788 <anchor 0 300> mark @TOP; pos mark altmark788 <anchor 0 300> mark @TOP; } mkmk;'''
        if label=='features':feature+='''feature ccmp { script grek; language dflt; sub extension788 by alt788; sub mark788 by altmark788; sub '''+y+''' by alt788; } ccmp;'''
        addOpenTypeFeaturesFromString(f,feature)
    tables=[]
    for fmt,enc in [(4,1),(12,10)]:
        t=CmapSubtable.newSubtable(fmt);t.platformID,t.platEncID,t.language=3,enc,0;t.cmap={cp:g for cp,g in mapping.items() if fmt==12 or cp<=0xffff};tables.append(t)
    f['cmap'].tables=tables
    for r in f['name'].names:
        if r.nameID in (1,4,6,16):r.string=('GreekExtension'+label.title()+'788').encode(r.getEncoding())
    path=HERE/f'788-{label}.ttf';f.save(path,reorderTables=False)
    check=TTFont(path,recalcTimestamp=False,checkChecksums=2);assert check.getBestCmap()==mapping
    manifest['fonts'][label]={'sha256':hashlib.sha256(path.read_bytes()).hexdigest(),'cmap':{f'{cp:X}':check.getGlyphID(g) for cp,g in mapping.items()},'sentinel':check['hmtx'][mapping[ord('Q')]][0]*20/upem}
contracts=[]
for r in extensions:
    cp=r['cp'];text='\u03b1'+chr(cp)+'X'
    # Every Greek scalar must select grek-only features even next to Latin.
    contracts.append(('feature-'+f'{cp:X}',text,'features','features',[],True))
    if r['mark']:
        for mode in ['named','installed']:
            contracts.append((mode+'-'+f'{cp:X}',text,'whole','base,whole' if mode=='named' else 'base,trap',['whole'] if mode=='installed' else [],False))
for cp in negative:
    # Common/Unknown adopts matching strong neighbors, not a block script.
    for context,left,right in [('latin','A','X'),('greek','\u03b1','\u03b1'),
                               ('greek-latin','\u03b1','X'),('latin-greek','A','\u03b1')]:
        contracts.append((context+'-'+f'{cp:X}',left+chr(cp)+right,'features','features',[],context=='greek'))
contracts += [('ordinary','XXX','base','base,whole',[],False),
              ('latin-inherited','A\u0301X','features','features',[],False),
              ('greek-inherited','\u03b1\u0301X','features','features',[],True),
              ('coptic-inherited','\u03e2\u0301X','features','features',[],False)]
for name,text,label,families,paths,active in contracts:
    offsets=[];off=0
    for ch in text:offsets.append(off);off+=len(ch.encode())
    # Explicit independent script/font runs, never decisions read from Litebird.
    if label=='base':runs=[('base',text,0,'Latn')]
    elif label!='features':runs=[('whole',text[:2],0,'Grek'),('base',text[2:],2,'Latn')]
    elif name.startswith('greek-latin-'):
        runs=[('features',text[:1],0,'Grek'),('features',text[1:],1,'Latn')]
    elif name.startswith('latin-greek-'):
        runs=[('features',text[:2],0,'Latn'),('features',text[2:],2,'Grek')]
    elif name.startswith('greek-') and name!='greek-inherited':runs=[('features',text,0,'Grek')]
    elif name=='coptic-inherited':runs=[('features',text[:2],0,'Copt'),('features',text[2:],2,'Latn')]
    else:runs=[('features',text[:2],0,'Grek' if active else 'Latn'),('features',text[2:],2,'Latn')]
    rows=[];pixels=set();pen=0
    for face_label,chosen,start,sc in runs:
        face=hb.Face((HERE/f'788-{face_label}.ttf').read_bytes());hf=hb.Font(face);hf.scale=(face.upem,face.upem)
        b=hb.Buffer();b.add_codepoints(list(map(ord,chosen)));b.direction='ltr';b.script=sc;b.language='und';hb.shape(hf,b)
        font=TTFont(HERE/f'788-{face_label}.ttf')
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
(HERE/'788-greek-core-oracle.json').write_text(json.dumps(manifest,indent=2,ensure_ascii=False)+'\n')
print('fontTools',version,'HarfBuzz',hb.version_string(),'Unicode',properties['unicode'],len(extensions),'characters,',len(manifest['cases']),'expected runs')
