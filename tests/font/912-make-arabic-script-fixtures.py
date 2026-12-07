#!/usr/bin/env python3
"""Unicode17 property/fontTools/HarfBuzz witnesses for Arabic repertoire."""
import hashlib
import json
from pathlib import Path
import subprocess
from fontTools import version
from fontTools.unicodedata import script, Scripts
from fontTools.ttLib import TTFont
from fontTools.ttLib.tables._c_m_a_p import CmapSubtable
from fontTools.pens.ttGlyphPen import TTGlyphPen
from fontTools.feaLib.builder import addOpenTypeFeaturesFromString
import uharfbuzz as hb
import unicodedata2 as ucd
assert ucd.unidata_version=='17.0.0'
from importlib.metadata import version as package_version
from bidi import algorithm as bidi_algorithm, get_display
assert package_version('python-bidi')=='0.6.7'
assert hb.__version__=='0.52.0' and hb.version_string()=='12.1.0'


def visual_indices(text, negatives):
    # Unicode17 bidi classes, including Arabic Extended-C's AL default for
    # unassigned values. Two independent UAX9 implementations must agree on
    # source indices. Rust gets distinct older class-equivalent representatives:
    # its bundled property revision need not know new Unicode17 assignments.
    # This fixture has no paired brackets, explicit formatting or mirroring.
    storage=bidi_algorithm.get_empty_storage()
    storage['base_level']=0;storage['base_dir']='L'
    bidi_algorithm.get_embedding_levels(text,storage)
    representatives=[]
    for i,row in enumerate(storage['chars']):
        cp=ord(row['ch']);kind=reference_bidi(cp)
        assigned=ucd.bidirectional(row['ch'])
        if assigned:assert assigned==kind
        else:assert cp in negatives and kind=='AL' and 0x10ec0<=cp<=0x10eff
        assert kind in ('AL','NSM','L','ON','R','AN') and not ucd.mirrored(row['ch'])
        row['source_index']=i;row['type']=row['orig']=kind
        representative=chr({'AL':0x627,'NSM':0x301,'L':0x41,'ON':0x2600,'R':0x5d0,'AN':0x660}[kind]+i)
        assert ucd.bidirectional(representative)==kind and not ucd.mirrored(representative)
        representatives.append(representative)
    assert len(set(representatives))==len(text)
    for name in ['explicit_embed_and_overrides','resolve_weak_types',
                 'resolve_neutral_types','resolve_implicit_levels',
                 'reorder_resolved_levels','apply_mirroring']:
        getattr(bidi_algorithm,name)(storage,False)
    python_indices=[row['source_index'] for row in storage['chars']]
    rust_indices=[representatives.index(ch) for ch in get_display(''.join(representatives),base_dir='L')]
    assert python_indices==rust_indices, (text,python_indices,rust_indices)
    return python_indices


HERE=Path(__file__).resolve().parent
source=HERE.parent/'wpt/fonts/Ahem.ttf'
# Pinned independent Unicode17 UCD source, including normative @missing data.
# https://github.com/unicode-org/unicodetools/blob/48afe632bf194a20bcd27c3488b49dc23274b684/unicodetools/data/ucd/17.0.0/extracted/DerivedBidiClass.txt
bidi_data=(HERE/'912-DerivedBidiClass-17.0.0.txt').read_bytes()
bidi_sha256=hashlib.sha256(bidi_data).hexdigest()
assert bidi_sha256=='4867b4b7f0731ed1bfcd34cc6251211ff1542541fce0734b6fbda139ee80b3a4'
bidi_explicit=[];bidi_defaults=[]
for line in bidi_data.decode().splitlines():
    if line.startswith('# @missing:'):
        value=line.removeprefix('# @missing:').strip()
        destination=bidi_defaults
    else:
        value=line.split('#')[0].strip()
        if not value:continue
        destination=bidi_explicit
    span,kind=map(str.strip,value.split(';'))
    bounds=span.split('..');lo=int(bounds[0],16);hi=int(bounds[-1],16)
    destination.append((lo,hi,{'Left_To_Right':'L','Right_To_Left':'R','Arabic_Letter':'AL','European_Terminator':'ET'}.get(kind,kind)))
def reference_bidi(cp):
    result=None
    for lo,hi,kind in bidi_defaults:
        if lo<=cp<=hi:result=kind
    for lo,hi,kind in bidi_explicit:
        if lo<=cp<=hi:return kind
    assert result is not None
    return result

# Exhaust the Unicode17 Script property, not an engine table or block-name list.
node=subprocess.run(['node','-e',r'''const rows=[];for(let c=0;c<=0x10ffff;c++){const s=String.fromCodePoint(c);if(/\p{Script=Arabic}/u.test(s))rows.push({cp:c,mark:/\p{Mark}/u.test(s)});}console.log(JSON.stringify({node:process.version,unicode:process.versions.unicode,rows}));'''],text=True,capture_output=True,check=True)
properties=json.loads(node.stdout);assert properties['unicode']=='17.0'
all_arabic=properties['rows'];extensions=[r for r in all_arabic if 0x10ec0<=r['cp']<=0x10eff]
assert 'Scripts-17.0.0.txt' in Path(Scripts.__file__).read_text()
assert version=='4.61.1', 'pin fontTools Unicode17, not a future Unicode revision'
assert [r['cp'] for r in all_arabic]==[cp for cp in range(0x110000) if script(cp)=='Arab'] # exhaustive independent script data
assert len(all_arabic)==1413 and len(extensions)==21
ranges=[]
for row in extensions:
    cp=row['cp']
    if ranges and ranges[-1][1]+1==cp:ranges[-1][1]=cp
    else:ranges.append([cp,cp])
assert ranges==[[0x10ec2,0x10ec7],[0x10ed0,0x10ed8],[0x10efa,0x10eff]]
# Exhaust the old Arabic block spans independently of the production predicate.
negative=[]
for cp in range(0x10ec0,0x10f00):
    if script(cp)!='Arab':negative.append(cp)
assert len(negative)==43
assert sum(script(cp)=='Zyyy' for cp in negative)==0
assert all(script(cp) in ('Zyyy','Zzzz') for cp in negative)
node_negative=subprocess.run(['node','-e',r'''const rows=[];for(const [lo,hi] of [[0x10ec0,0x10eff]])for(let cp=lo;cp<=hi;cp++){const ch=String.fromCodePoint(cp);if(!/\p{Script=Arabic}/u.test(ch))rows.push(cp);}console.log(JSON.stringify(rows));'''],text=True,capture_output=True,check=True)
assert json.loads(node_negative.stdout)==negative
base_cps={0x3b1,0x3e2,0x627,0x661,0x41,0x42,0x51,0x58,0x410}
extra_marks={0x1d242,0x301,0x20dd,0x34f,0x200c,0x200d,0xfe0f,0xe0100,0x1f3fb}
manifest={'fonttools':version,'uharfbuzz':hb.__version__,'harfbuzz':hb.version_string(),'node':properties['node'],'unicode':properties['unicode'],
          'derived_bidi_class_sha256':bidi_sha256,'unicodedata2':ucd.unidata_version,'bidi_crosscheck':'source-index class-equivalent Rust representatives; no brackets/format/mirroring','python_bidi':package_version('python-bidi'),'cli_base_direction':'L','source_sha256':hashlib.sha256(source.read_bytes()).hexdigest(),'all_arabic':all_arabic,'extensions':extensions,'extension_ranges':ranges,'non_arabic_core':negative,'fonts':{},'cases':[]}
for label in ['base','whole','features']:
    f=TTFont(source,recalcTimestamp=False);old=f.getBestCmap();x,y,z,space=[old[ord(c)] for c in 'XYZ '];upem=f['head'].unitsPerEm
    for name,(_,bearing) in list(f['hmtx'].metrics.items()):f['hmtx'].metrics[name]=(upem,bearing)
    f['hmtx'].metrics[y]=(upem*2,0);f['hmtx'].metrics[z]=(upem*3,0)
    mapping={cp:x if label=='base' else y for cp in base_cps};mapping[ord('X')]=x;mapping[0x20]=space
    if label!='base':
        order=f.getGlyphOrder()[:]
        for name,width,height,advance in [('mark912',200,200,0),('altmark912',400,200,0),('extension912',1000,1000,1000),('alt912',1500,1000,3000)]:
            pen=TTGlyphPen(None);pen.moveTo((0,0));pen.lineTo((width,0));pen.lineTo((width,height));pen.lineTo((0,height));pen.closePath()
            f['glyf'][name]=pen.glyph();f['hmtx'].metrics[name]=(advance,0);order.append(name)
        f.setGlyphOrder(order)
        for r in extensions:
            if r['cp']!=0x627:mapping[r['cp']]='mark912' if r['mark'] else 'extension912'
        mapping.update({cp:'mark912' for cp in extra_marks})
        mapping.update({cp:'extension912' for cp in negative});mapping[0x1f600]='extension912'
        feature='''languagesystem DFLT dflt; languagesystem latn dflt; languagesystem arab dflt;
markClass mark912 <anchor 0 0> @TOP; markClass altmark912 <anchor 0 0> @TOP;
feature mark { pos base '''+y+''' <anchor 500 1000> mark @TOP; pos base alt912 <anchor 500 1000> mark @TOP; } mark;
feature mkmk { pos mark mark912 <anchor 0 300> mark @TOP; pos mark altmark912 <anchor 0 300> mark @TOP; } mkmk;'''
        if label=='features':feature+='''feature ccmp { script arab; language dflt; sub extension912 by alt912; sub mark912 by altmark912; sub '''+y+''' by alt912; } ccmp;'''
        addOpenTypeFeaturesFromString(f,feature)
    tables=[]
    for fmt,enc in [(4,1),(12,10)]:
        t=CmapSubtable.newSubtable(fmt);t.platformID,t.platEncID,t.language=3,enc,0;t.cmap={cp:g for cp,g in mapping.items() if fmt==12 or cp<=0xffff};tables.append(t)
    f['cmap'].tables=tables
    for r in f['name'].names:
        if r.nameID in (1,4,6,16):r.string=('ArabicExtension'+label.title()+'912').encode(r.getEncoding())
    path=HERE/f'912-{label}.ttf';f.save(path,reorderTables=False)
    check=TTFont(path,recalcTimestamp=False,checkChecksums=2);assert check.getBestCmap()==mapping
    manifest['fonts'][label]={'sha256':hashlib.sha256(path.read_bytes()).hexdigest(),'cmap':{f'{cp:X}':check.getGlyphID(g) for cp,g in mapping.items()},'sentinel':check['hmtx'][mapping[ord('Q')]][0]*20/upem}
contracts=[]
for r in extensions:
    cp=r['cp'];text='\u0627'+chr(cp)+'X'
    # Every Arabic scalar must select arabic-only features even next to Latin.
    contracts.append(('feature-'+f'{cp:X}',text,'features','features',[],True))
    if r['mark']:
        for mode in ['named','installed']:
            contracts.append((mode+'-'+f'{cp:X}',text,'whole','base,whole' if mode=='named' else 'base,trap',['whole'] if mode=='installed' else [],False))
for cp in negative:
    # Common/Unknown adopts matching strong neighbors, not a block script.
    for context,left,right in [('latin','A','X'),('arabic','\u0627','\u0627'),
                               ('arabic-latin','\u0627','X'),('latin-arabic','A','\u0627')]:
        contracts.append((context+'-'+f'{cp:X}',left+chr(cp)+right,'features','features',[],context=='arabic'))
contracts += [('ordinary','XXX','base','base,whole',[],False),
              ('latin-inherited','A\u0301X','features','features',[],False),
              ('arabic-inherited','\u0627\u0301X','features','features',[],True),
              ('coptic-inherited','\u03e2\u0301X','features','features',[],False),
              ('named-inherited','\u0627\u0301X','whole','base,whole',[],False),
              ('installed-inherited','\u0627\u0301X','whole','base,trap',['whole'],False)]
contracts += [('digit-control','A\u0661X','features','features',[],False),
              ('arabic-digit-context','\u0627\u0661\u0627','features','features',[],False)]
assert len(contracts)==213
for name,text,label,families,paths,active in contracts:
    offsets=[];off=0
    for ch in text:offsets.append(off);off+=len(ch.encode())
    # Explicit independent script/font runs, never decisions read from Litebird.
    if label=='base':runs=[('base',text,0,'Latn')]
    elif label!='features':runs=[('whole',text[:2],0,'Arab'),('base',text[2:],2,'Latn')]
    elif name=='arabic-digit-context':
        runs=[('features',text[:1],0,'Arab'),('features',text[1:2],1,'Latn'),('features',text[2:],2,'Arab')]
    elif name.startswith('arabic-latin-'):
        runs=[('features',text[:1],0,'Arab'),('features',text[1:],1,'Latn')]
    elif name.startswith('latin-arabic-'):
        runs=[('features',text[:2],0,'Latn'),('features',text[2:],2,'Arab')]
    elif name.startswith('arabic-') and name!='arabic-inherited':runs=[('features',text,0,'Arab')]
    elif name=='coptic-inherited':runs=[('features',text[:2],0,'Copt'),('features',text[2:],2,'Latn')]
    else:runs=[('features',text[:2],0,'Arab' if active else 'Latn'),('features',text[2:],2,'Latn')]
    rows=[];pixels=set();pen=0
    for face_label,chosen,start,sc in runs:
        face=hb.Face((HERE/f'912-{face_label}.ttf').read_bytes());hf=hb.Font(face);hf.scale=(face.upem,face.upem)
        b=hb.Buffer();b.add_codepoints(list(map(ord,chosen)));b.direction='rtl' if sc=='Arab' else 'ltr';b.script=sc;b.language='und';hb.shape(hf,b)
        font=TTFont(HERE/f'912-{face_label}.ttf')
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
# The public shaping API's rows above are script-itemized visual-RTL runs.
# CSS painting additionally applies UAX9 to the paragraph. Compute its ink
# independently from the same glyph outlines, ordered by the two bidi oracles.
for case in manifest['cases']:
    text=case['text'];offsets=[];off=0
    for ch in text:offsets.append(off);off+=len(ch.encode())
    groups={}
    for row in case['rows']:groups.setdefault(row['cluster'],[]).append(row)
    cli_rows=[];seen=set()
    for i in visual_indices(text,negative):
        cluster=offsets[i]
        if cluster not in groups:continue # attached marks share their base's cluster
        if cluster in seen:continue
        seen.add(cluster);cli_rows.extend(groups[cluster])
    assert len(cli_rows)==len(case['rows'])
    pen=0;pixels=set()
    for row in cli_rows:
        font=TTFont(HERE/f"912-{row['font']}.ttf")
        glyph=font['glyf'][font.getGlyphName(row['glyph'])];upem=font['head'].unitsPerEm
        if glyph.numberOfContours:
            l,r=[round(pen+row['x_offset']+v*20/upem) for v in (glyph.xMin,glyph.xMax)]
            bot,top=[round(row['y_offset']+v*20/upem) for v in (glyph.yMin,glyph.yMax)]
            pixels.update((x,y) for x in range(l,r) for y in range(bot,top))
        pen+=row['advance']
    case['cli_visual_clusters']=[row['cluster'] for row in cli_rows]
    case['ink_extent']=max(x for x,y in pixels)-min(x for x,y in pixels)+1
    case['black_area']=len(pixels)
(HERE/'912-arabic-script-oracle.json').write_text(json.dumps(manifest,indent=2,ensure_ascii=False)+'\n')
print('fontTools',version,'HarfBuzz',hb.version_string(),'Unicode',properties['unicode'],len(extensions),'characters,',len(manifest['cases']),'expected runs')
