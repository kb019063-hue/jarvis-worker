#!/usr/bin/env python3
"""Independent CCC/category/script inventory and fontTools/HarfBuzz run oracle."""
import hashlib
import json
from pathlib import Path
import subprocess
import unicodedata as ud
from fontTools import version
from fontTools.unicodedata import script
from fontTools.ttLib import TTFont
from fontTools.ttLib.tables._c_m_a_p import CmapSubtable
from fontTools.pens.ttGlyphPen import TTGlyphPen
from fontTools.feaLib.builder import addOpenTypeFeaturesFromString
import uharfbuzz as hb

HERE=Path(__file__).resolve().parent
source=HERE.parent/'wpt/fonts/Ahem.ttf'
# Independent representative scripts. This is not an exhaustive Unicode 17
# script itemization or shaping corpus; Unicode 14 supplies CCC/category.
bases={'Zinh':0x41,'Zyyy':0x41,'Cyrl':0x410,'Deva':0x915,'Thaa':0x780,'Thai':0xe01,'Laoo':0xe81}
candidates=[cp for cp in range(0x110000) if ud.category(chr(cp)).startswith('M') and ud.combining(chr(cp))==0 and script(cp) in bases]
node=subprocess.run(['node','-e',r'''let s='';process.stdin.on('data',c=>s+=c);process.stdin.on('end',()=>console.log(JSON.stringify({node:process.version,unicode:process.versions.unicode,ordinary:JSON.parse(s).filter(c=>!(/\p{Default_Ignorable_Code_Point}/u.test(String.fromCodePoint(c))))})));'''],input=json.dumps(candidates),text=True,capture_output=True,check=True)
properties=json.loads(node.stdout)
inventory=[{'base':bases[script(cp)],'mark':cp,'category':ud.category(chr(cp)),'script':script(cp)} for cp in properties['ordinary']]
# Existing itemization treats the out-of-block Devanagari U+A8FF as Common,
# not Dev2. Keep its actual cmap coverage, but record a deferred negative
# rather than expanding script itemization in this matching-only change.
deferred=[r for r in inventory if r['mark']==0xa8ff]
inventory=[r for r in inventory if r['mark']!=0xa8ff]
base_cps={r['base'] for r in inventory+deferred}|{ord(c) for c in 'ABXQ'}|{0x1f600}
mark_cps={r['mark'] for r in inventory+deferred}|{0x301,0x323,0x20dd,0x20de,0x1abe,0x93e,0x903,0x1cf00}
excluded={0x34f,0x200c,0x200d,0x180b,0x180f,0xfe00,0xfe0e,0xfe0f,0xe0100,0xe0020,0x1f3fb,0xff9e,0xff9f}
manifest={'fonttools':version,'unicode':ud.unidata_version,'uharfbuzz':hb.__version__,'harfbuzz':hb.version_string(),
          'node':properties['node'],'node_unicode':properties['unicode'],'source_sha256':hashlib.sha256(source.read_bytes()).hexdigest(),
          'fonts':{},'inventory':inventory,'deferred_itemization':deferred,'cases':[]}
for label in ['base','partial','whole']:
    f=TTFont(source,recalcTimestamp=False);old=f.getBestCmap();x,y,space=[old[ord(c)] for c in 'XY '];upem=f['head'].unitsPerEm
    for name,(_,bearing) in list(f['hmtx'].metrics.items()):f['hmtx'].metrics[name]=(upem,bearing)
    f['hmtx'].metrics[y]=(upem*2,0)
    mapping={cp:x if label=='base' else y for cp in base_cps};mapping[0x20]=space;mapping[ord('X')]=x
    if label!='base':
        pen=TTGlyphPen(None);pen.moveTo((0,0));pen.lineTo((200,0));pen.lineTo((200,200));pen.lineTo((0,200));pen.closePath()
        order=f.getGlyphOrder()[:];f['glyf']['mark742']=pen.glyph();f['hmtx'].metrics['mark742']=(0,0);f.setGlyphOrder(order+['mark742'])
        for cp in mark_cps|excluded if label=='whole' else {0x301,0x323}:
            mapping[cp]=x if ud.category(chr(cp))=='Mc' else 'mark742'
        addOpenTypeFeaturesFromString(f,'''languagesystem DFLT dflt; languagesystem latn dflt; languagesystem cyrl dflt; languagesystem dev2 dflt; languagesystem deva dflt; languagesystem thai dflt; languagesystem lao dflt; languagesystem thaa dflt;
markClass mark742 <anchor 0 0> @TOP;
feature mark { pos base '''+y+''' <anchor 500 1000> mark @TOP; } mark;
feature mkmk { pos mark mark742 <anchor 0 300> mark @TOP; } mkmk;''')
    tables=[]
    for fmt,enc in [(4,1),(12,10)]:
        t=CmapSubtable.newSubtable(fmt);t.platformID,t.platEncID,t.language=3,enc,0;t.cmap={cp:g for cp,g in mapping.items() if fmt==12 or cp<=0xffff};tables.append(t)
    f['cmap'].tables=tables
    for r in f['name'].names:
        if r.nameID in (1,4,6,16):r.string=('ZeroCcc'+label.title()+'742').encode(r.getEncoding())
    path=HERE/f'742-{label}.ttf';f.save(path,reorderTables=False)
    check=TTFont(path,recalcTimestamp=False,checkChecksums=2);assert check.getBestCmap()==mapping
    manifest['fonts'][label]={'sha256':hashlib.sha256(path.read_bytes()).hexdigest(),'cmap':{f'{cp:X}':check.getGlyphID(g) for cp,g in mapping.items()},'sentinel':check['hmtx'][mapping[ord('Q')]][0]*20/upem}
contracts=[
    ('ordinary','XXX','Latn','base','base,whole'),
    ('enclosing','A\u20ddXX','Latn','whole','base,whole'),
    ('two-enclosing','A\u20dd\u20deXX','Latn','whole','base,whole'),
    ('mixed-zero-last','B\u0301\u20ddXX','Latn','whole','base,whole'),
    ('mixed-zero-first','B\u20dd\u0301XX','Latn','whole','base,whole'),
    ('mixed-three','B\u0323\u20dd\u0301XX','Latn','whole','base,whole'),
    ('supplementary-base','\U0001f600\u20ddXX','Latn','whole','base,whole'),
    ('supplementary-mark','A\U0001cf00XX','Latn','whole','base,whole'),
    ('parentheses-overlay','A\u1abeXX','Latn','whole','base,whole'),
    ('cyrillic','\u0410\u0488XX','Cyrl','whole','base,whole'),
    ('spacing-matra','\u0915\u093eXX','Deva','whole','base,whole'),
    ('spacing-visarga','\u0915\u0903XX','Deva','whole','base,whole'),
    ('skip-partial','B\u0301\u20ddXX','Latn','whole','base,partial,whole'),
]
for mode in ['named','installed']:
    for name,text,sc,label,families in contracts:
        n=len(text)-2 if name!='ordinary' else 0
        runs=[('base',text,0)] if not n else [(label,text[:n],0),('base',text[n:],n)]
        offsets=[];off=0
        for ch in text:offsets.append(off);off+=len(ch.encode())
        rows=[];pixels=set();pen=0
        for face_label,chosen,start in runs:
            face=hb.Face((HERE/f'742-{face_label}.ttf').read_bytes());hf=hb.Font(face);hf.scale=(face.upem,face.upem)
            b=hb.Buffer();b.add_codepoints(list(map(ord,chosen)));b.direction='ltr';b.script=sc if start==0 else 'Latn';b.language='und';hb.shape(hf,b)
            font=TTFont(HERE/f'742-{face_label}.ttf')
            for g,p in zip(b.glyph_infos,b.glyph_positions):
                glyph=font['glyf'][font.getGlyphName(g.codepoint)]
                adv=p.x_advance*20/face.upem;xo=p.x_offset*20/face.upem;yo=p.y_offset*20/face.upem
                rows.append({'font':face_label,'glyph':g.codepoint,'advance':adv,'x_offset':xo,'y_offset':yo,'cluster':offsets[start+g.cluster]})
                if glyph.numberOfContours:
                    l,r=[round(pen+xo+v*20/face.upem) for v in (glyph.xMin,glyph.xMax)]
                    bot,top=[round(yo+v*20/face.upem) for v in (glyph.yMin,glyph.yMax)]
                    pixels.update((x,y) for x in range(l,r) for y in range(bot,top))
                pen+=adv
        manifest['cases'].append({'name':mode+'-'+name,'mode':mode,'text':text,'families':families if mode=='named' else 'base,trap','direction':'ltr',
            'installed':[label] if mode=='installed' and n else [],'rows':rows,'advance':pen,'ink_extent':max(x for x,y in pixels)-min(x for x,y in pixels)+1,'black_area':len(pixels)})
(HERE/'742-zero-ccc-oracle.json').write_text(json.dumps(manifest,indent=2,ensure_ascii=False)+'\n')
print('fontTools',version,'Unicode',ud.unidata_version,'HarfBuzz',hb.version_string(),len(inventory),'CCC-zero marks,',len(manifest['cases']),'expected runs')
