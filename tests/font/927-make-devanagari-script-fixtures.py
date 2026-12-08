#!/usr/bin/env python3
"""Unicode17 property/fontTools/HarfBuzz witnesses for Devanagari repertoire."""
import hashlib
import json
from pathlib import Path
import subprocess
from fontTools import version
from fontTools.unicodedata import script, script_extension, Scripts
from fontTools.ttLib import TTFont
from fontTools.ttLib.tables._c_m_a_p import CmapSubtable
from fontTools.pens.ttGlyphPen import TTGlyphPen
from fontTools.feaLib.builder import addOpenTypeFeaturesFromString
import uharfbuzz as hb

assert hb.__version__=='0.52.0' and hb.version_string()=='12.1.0'
HERE=Path(__file__).resolve().parent
source=HERE.parent/'wpt/fonts/Ahem.ttf'
# Exhaust the Unicode17 Script property, not an engine table or block-name list.
node=subprocess.run(['node','-e',r'''const rows=[];for(let c=0;c<=0x10ffff;c++){const s=String.fromCodePoint(c);if(/\p{Script=Devanagari}/u.test(s))rows.push({cp:c,mark:/\p{Mark}/u.test(s)});}console.log(JSON.stringify({node:process.version,unicode:process.versions.unicode,rows}));'''],text=True,capture_output=True,check=True)
properties=json.loads(node.stdout);assert properties['unicode']=='17.0'
all_devanagari=properties['rows'];extensions=all_devanagari
assert 'Scripts-17.0.0.txt' in Path(Scripts.__file__).read_text()
assert version=='4.61.1', 'pin fontTools Unicode17, not a future Unicode revision'
assert [r['cp'] for r in all_devanagari]==[cp for cp in range(0x110000) if script(cp)=='Deva'] # exhaustive independent script data
assert len(extensions)==164
ranges=[]
for row in extensions:
    cp=row['cp']
    if ranges and ranges[-1][1]+1==cp:ranges[-1][1]=cp
    else:ranges.append([cp,cp])
assert ranges==[[0x900,0x950],[0x955,0x963],[0x966,0x97f],[0xa8e0,0xa8ff],[0x11b00,0x11b09]]
negative=[cp for cp in range(0x900,0x980) if script(cp)!='Deva']
assert negative==[0x951,0x952,0x953,0x954,0x964,0x965]
assert all(script(cp)=='Zinh' for cp in negative[:4])
assert all(script(cp)=='Zyyy' for cp in negative[4:])
node_negative=subprocess.run(['node','-e',r'''const rows=[];for(let cp=0x900;cp<=0x97f;cp++)if(!/\p{Script=Devanagari}/u.test(String.fromCodePoint(cp)))rows.push(cp);console.log(JSON.stringify(rows));'''],text=True,capture_output=True,check=True)
assert json.loads(node_negative.stdout)==negative
scx_node=subprocess.run(['node','-e',r'''for(const cp of [0x964,0x965]){const s=String.fromCodePoint(cp);if(!/\p{Script=Common}/u.test(s)||/\p{Script=Devanagari}/u.test(s)||!/\p{Script_Extensions=Devanagari}/u.test(s))throw Error('danda properties');}'''],text=True,capture_output=True,check=True)
assert all('Deva' in script_extension(cp) for cp in (0x964,0x965))
negative=negative[4:] # the four Inherited marks already have contextual policy
base_cps={0x30,0x3b1,0x3e2,0x915,0x41,0x42,0x51,0x58,0x410}
extra_marks={0x951,0x952,0x953,0x954,0x1d242,0x301,0x20dd,0x34f,0x200c,0x200d,0xfe0f,0xe0100,0x1f3fb}
manifest={'fonttools':version,'uharfbuzz':hb.__version__,'harfbuzz':hb.version_string(),'node':properties['node'],'unicode':properties['unicode'],
          'source_sha256':hashlib.sha256(source.read_bytes()).hexdigest(),'all_devanagari':all_devanagari,'extensions':extensions,'extension_ranges':ranges,'common_danda':negative,'inherited_core':list(range(0x951,0x955)),'danda_script_extensions':{f'{cp:X}':sorted(script_extension(cp)) for cp in negative},'fonts':{},'cases':[]}
for label in ['base','whole','features','nominal']:
    f=TTFont(source,recalcTimestamp=False);old=f.getBestCmap();x,y,z,space=[old[ord(c)] for c in 'XYZ '];upem=f['head'].unitsPerEm
    for name,(_,bearing) in list(f['hmtx'].metrics.items()):f['hmtx'].metrics[name]=(upem,bearing)
    f['hmtx'].metrics[y]=(upem*2,0);f['hmtx'].metrics[z]=(upem*3,0)
    mapping={cp:x if label=='base' else y for cp in base_cps};mapping[ord('X')]=x;mapping[0x20]=space
    if label!='base':
        order=f.getGlyphOrder()[:]
        for name,width,height,advance in [('mark927',200,200,0),('altmark927',400,200,0),('extension927',1000,1000,1000),('alt927',1500,1000,3000)]:
            pen=TTGlyphPen(None);pen.moveTo((0,0));pen.lineTo((width,0));pen.lineTo((width,height));pen.lineTo((0,height));pen.closePath()
            f['glyf'][name]=pen.glyph();f['hmtx'].metrics[name]=(advance,0);order.append(name)
        f.setGlyphOrder(order)
        for r in extensions:
            if r['cp']!=0x915:mapping[r['cp']]='mark927' if r['mark'] else 'extension927'
        mapping.update({cp:'mark927' for cp in extra_marks})
        mapping.update({cp:'extension927' for cp in negative});mapping[0x1f600]='extension927'
        feature='''languagesystem DFLT dflt; languagesystem latn dflt; languagesystem dev2 dflt; languagesystem deva dflt;
markClass mark927 <anchor 0 0> @TOP; markClass altmark927 <anchor 0 0> @TOP;
feature mark { pos base '''+y+''' <anchor 500 1000> mark @TOP; pos base alt927 <anchor 500 1000> mark @TOP; } mark;
feature mkmk { pos mark mark927 <anchor 0 300> mark @TOP; pos mark altmark927 <anchor 0 300> mark @TOP; } mkmk;'''
        if label in ('features','nominal'):feature+='''feature ccmp { script dev2; language dflt; sub extension927 by alt927; sub mark927 by altmark927; sub '''+y+''' by alt927; } ccmp;'''
        addOpenTypeFeaturesFromString(f,feature)
    # Isolate script identity from the separate, pre-existing dev2 nukta
    # normalization gap: a covered precomposed scalar cannot decompose if
    # its nukta is absent. Keep the rich font as a failing diagnostic too.
    if label=='nominal': del mapping[0x93c]
    tables=[]
    for fmt,enc in [(4,1),(12,10)]:
        t=CmapSubtable.newSubtable(fmt);t.platformID,t.platEncID,t.language=3,enc,0;t.cmap={cp:g for cp,g in mapping.items() if fmt==12 or cp<=0xffff};tables.append(t)
    f['cmap'].tables=tables
    for r in f['name'].names:
        if r.nameID in (1,4,6,16):r.string=('DevanagariExtension'+label.title()+'927').encode(r.getEncoding())
    path=HERE/f'927-{label}.ttf';f.save(path,reorderTables=False)
    check=TTFont(path,recalcTimestamp=False,checkChecksums=2);assert check.getBestCmap()==mapping
    manifest['fonts'][label]={'sha256':hashlib.sha256(path.read_bytes()).hexdigest(),'cmap':{f'{cp:X}':check.getGlyphID(g) for cp,g in mapping.items()},'sentinel':check['hmtx'][mapping[ord('Q')]][0]*20/upem}
# Explicit font/script runs. Every character in these contracts is bidi L or
# NSM, with no formatting or mirrored glyphs; paragraph visual order is logical.
contracts=[]
normalization_scalars={0x929,0x934,*range(0x958,0x960)}
def add(name,text,runs,families='features',installed=()):
    contracts.append((name,text,runs,families,list(installed)))
for r in extensions:
    cp=r['cp']
    # Isolate each scalar's plan from Indic syllable reordering, which is a
    # different open task. No dotted-circle glyph exists in these fonts.
    text=chr(cp)+'X'
    label='nominal' if cp in normalization_scalars else 'features'
    add('feature-'+f'{cp:X}',text,[(label,text[:1],0,'Deva'),(label,'X',1,'Latn')],label)
for cp in negative:
    c=chr(cp)
    for context,left,right,ls,rs in [
        ('latin','A','X','Latn','Latn'),
        ('devanagari','\u0915','\u0915','Deva','Deva'),
        ('greek','\u03b1','\u03b1','Grek','Grek'),
        ('cyrillic','\u0410','\u0410','Cyrl','Cyrl'),
        ('devanagari-latin','\u0915','X','Deva','Latn'),
        ('latin-devanagari','A','\u0915','Latn','Deva')]:
        text=left+c+right
        # Danda's supported Devanagari Script_Extensions preference is
        # retained at either Dev2 boundary, including mixed contexts. A
        # separate Chromium158 trial rejected plain Common fallback there.
        runs=[('features',left,0,ls),('features',c,1,'Deva' if 'Deva' in (ls,rs) else ls if ls==rs else 'Latn'),('features',right,2,rs)]
        # Merge identical-script spans so HarfBuzz gets the full real run.
        merged=[]
        for f,t,start,sc in runs:
            if merged and merged[-1][3]==sc:
                pf,pt,ps,psc=merged[-1];merged[-1]=(pf,pt+t,ps,psc)
            else:merged.append((f,t,start,sc))
        add(context+'-'+f'{cp:X}',text,merged)
    for context,text,runs in [
        ('leading',c+'A',[('features',c+'A',0,'Latn')]),
        ('trailing','A'+c,[('features','A'+c,0,'Latn')]),
        # With neither boundary, retain the legacy Dev2 plan: layout also
        # calls the shaper on isolated words. The browser trial retains
        # this known mismatch rather than treating it as browser parity.
        ('alone',c,[('features',c,0,'Deva')])]:
        add(context+'-'+f'{cp:X}',text,runs)
    for context,text,scripts in [
        ('leading-deva',c+'\u0915',['Deva','Deva']),
        ('trailing-deva','\u0915'+c,['Deva','Deva']),
        ('double-deva-latin','\u0915'+c+c+'X',['Deva','Deva','Deva','Latn']),
        ('double-latin-deva','A'+c+c+'\u0915',['Latn','Deva','Deva','Deva']),
        ('spaced-deva-latin','\u0915 '+c+' X',['Deva','Latn','Deva','Latn','Latn']),
        ('spaced-latin-deva','A '+c+' \u0915',['Latn','Latn','Deva','Latn','Deva']),
        ('digit-deva-latin','\u09150'+c+'X',['Deva','Latn','Deva','Latn']),
        ('digit-latin-deva','A'+c+'0\u0915',['Latn','Deva','Latn','Deva'])]:
        runs=[]
        for i,(ch,sc) in enumerate(zip(text,scripts)):
            if runs and runs[-1][3]==sc:
                f,t,start,_=runs[-1];runs[-1]=(f,t+ch,start,sc)
            else:runs.append(('features',ch,i,sc))
        add(context+'-'+f'{cp:X}',text,runs)
for cp in range(0x951,0x955):
    for name,left,sc in [('latin','A','Latn'),('devanagari','\u0915','Deva')]:
        text=left+chr(cp)+'X'
        add(name+'-inherited-'+f'{cp:X}',text,[('features',text[:2],0,sc),('features','X',2,'Latn')])
# Preserve named/installed cluster matching on the existing extension mark.
for name,left,cp in [('inherited','\u0915',0x301),('extension','\u0915',0xa8ff)]:
    text=left+chr(cp)+'X'
    for mode in ['named','installed']:
        add(mode+'-'+name,text,[('whole',text[:2],0,'Deva'),('base','X',2,'Latn')],
            'base,whole' if mode=='named' else 'base,trap',['whole'] if mode=='installed' else [])
add('ordinary','XXX',[('base','XXX',0,'Latn')],'base,whole')
for cp in sorted(normalization_scalars):
    text=chr(cp)+'X'
    add('normalization-diagnostic-'+f'{cp:X}',text,[('features',text[:1],0,'Deva'),('features','X',1,'Latn')])
for cp in negative:
    text='A '+chr(cp)+' X'
    add('word-context-diagnostic-'+f'{cp:X}',text,[('features',text,0,'Latn')])
manifest['normalization_diagnostic']=[]
manifest['word_context_diagnostic']=[]
for name,text,runs,families,paths in contracts:
    offsets=[];off=0
    for ch in text:offsets.append(off);off+=len(ch.encode())
    rows=[];pixels=set();pen=0
    for face_label,chosen,start,sc in runs:
        face=hb.Face((HERE/f'927-{face_label}.ttf').read_bytes());hf=hb.Font(face);hf.scale=(face.upem,face.upem)
        b=hb.Buffer();b.add_codepoints(list(map(ord,chosen)));b.direction='ltr';b.script=sc;b.language='und';hb.shape(hf,b)
        font=TTFont(HERE/f'927-{face_label}.ttf')
        for g,p in zip(b.glyph_infos,b.glyph_positions):
            glyph=font['glyf'][font.getGlyphName(g.codepoint)]
            adv=p.x_advance*20/face.upem;xo=p.x_offset*20/face.upem;yo=p.y_offset*20/face.upem
            rows.append({'font':face_label,'glyph':g.codepoint,'advance':adv,'x_offset':xo,'y_offset':yo,'cluster':offsets[start+g.cluster]})
            if glyph.numberOfContours:
                l,r=[round(pen+xo+v*20/face.upem) for v in (glyph.xMin,glyph.xMax)]
                bot,top=[round(yo+v*20/face.upem) for v in (glyph.yMin,glyph.yMax)]
                pixels.update((x,y) for x in range(l,r) for y in range(bot,top))
            pen+=adv
    destination='normalization_diagnostic' if name.startswith('normalization-diagnostic-') else 'word_context_diagnostic' if name.startswith('word-context-diagnostic-') else 'cases'
    manifest[destination].append({'name':name,'text':text,'families':families,'installed':paths,'direction':'ltr','script_runs':[{'font':f,'text':t,'start':start,'script':sc} for f,t,start,sc in runs],'rows':rows,'advance':pen,
        'ink_extent':max(x for x,y in pixels)-min(x for x,y in pixels)+1,'black_area':len(pixels)})
(HERE/'927-devanagari-script-oracle.json').write_text(json.dumps(manifest,indent=2,ensure_ascii=False)+'\n')
assert len(manifest['cases'])==211 and len(manifest['normalization_diagnostic'])==10 and len(manifest['word_context_diagnostic'])==2
print('fontTools',version,'HarfBuzz',hb.version_string(),'Unicode',properties['unicode'],len(extensions),'characters,',len(manifest['cases']),'expected runs')
