#!/usr/bin/env python3
"""Independent Unicode NFC / fontTools / HarfBuzz isolated-pair oracle."""
import hashlib
import json
from pathlib import Path
import unicodedata as ud
from fontTools import version
from fontTools.ttLib import TTFont
from fontTools.ttLib.tables._c_m_a_p import CmapSubtable
import uharfbuzz as hb

HERE=Path(__file__).resolve().parent
source=HERE.parent/'wpt/fonts/Ahem.ttf'
# Enumerate canonical two-scalar spellings of single NFC characters without
# trusting the engine's composition table. All canonical NFD decompositions
# are indexed, including singleton aliases and recursively decomposed marks.
by_nfd={};targets=[]
for cp in range(0x110000):
    ch=chr(cp)
    if not ud.decomposition(ch) or ud.decomposition(ch).startswith('<'):continue
    nfd=ud.normalize('NFD',ch)
    by_nfd.setdefault(nfd,[]).append(cp)
    if ud.normalize('NFC',ch)==ch and len(nfd)>1:targets.append(cp)
pairs=set()
for cp in targets:
    nfd=ud.normalize('NFD',chr(cp))
    for split in range(1,len(nfd)):
        left,right=nfd[:split],nfd[split:]
        bases=by_nfd.get(left,[])+([ord(left)] if len(left)==1 else [])
        marks=by_nfd.get(right,[])+([ord(right)] if len(right)==1 else [])
        for base in bases:
            if ud.combining(chr(base)) or ud.category(chr(base)).startswith('M'):continue
            for mark in marks:
                if ud.combining(chr(mark)) and ud.normalize('NFC',chr(base)+chr(mark))==chr(cp):pairs.add((base,mark,cp))
# Canonical reordering can cross the split inside a precomposed base (e.g.
# circumflex + dot below), so also try each canonical starter spelling with
# every decomposable/composing mark in this finite Unicode-derived set.
starters={a for a,b,c in pairs};marks={b for a,b,c in pairs}
for a in starters:
    for b in marks:
        nfc=ud.normalize('NFC',chr(a)+chr(b))
        if len(nfc)==1:pairs.add((a,b,ord(nfc)))
pairs=sorted(pairs)
base_cps={ord(c) for c in 'AXQ'}|{0x212b,0xc2,0xc5,0x3b1,0x1f71,0xff21}
outputs={cp for a,b,cp in pairs}
manifest={'fonttools':version,'unicode':ud.unidata_version,'uharfbuzz':hb.__version__,
          'harfbuzz':hb.version_string(),'source_sha256':hashlib.sha256(source.read_bytes()).hexdigest(),
          'fonts':{},'pairs':pairs,'cases':[]}
for label in ['base','composite']:
    f=TTFont(source,recalcTimestamp=False);old=f.getBestCmap();x,z,space=old[ord('X')],old[ord('Z')],old[0x20]
    upem=f['head'].unitsPerEm
    for name,(_,bearing) in list(f['hmtx'].metrics.items()):f['hmtx'].metrics[name]=(upem,bearing)
    f['hmtx'].metrics[z]=(upem*3,0)
    mapping={ord('X'):x,ord('Q'):x if label=='base' else z,0x20:space}
    mapping.update({cp:x for cp in base_cps} if label=='base' else {cp:z for cp in outputs})
    if label=='base':mapping[ord('Q')]=x
    tables=[]
    for fmt,enc in [(4,1),(12,10)]:
        t=CmapSubtable.newSubtable(fmt);t.platformID,t.platEncID,t.language=3,enc,0
        t.cmap={cp:g for cp,g in mapping.items() if fmt==12 or cp<=0xffff};tables.append(t)
    f['cmap'].tables=tables
    for r in f['name'].names:
        if r.nameID in (1,4,6,16):r.string=('NormalizedPair'+label.title()+'721').encode(r.getEncoding())
    path=HERE/('721-'+label+'.ttf');f.save(path,reorderTables=False)
    check=TTFont(path,recalcTimestamp=False,checkChecksums=2);assert check.getBestCmap()==mapping
    manifest['fonts'][label]={'path':path.name,'sha256':hashlib.sha256(path.read_bytes()).hexdigest(),
                            'sentinel':check['hmtx'][mapping[ord('Q')]][0]*20/upem,
                            'cmap':{f'{cp:X}':check.getGlyphID(g) for cp,g in mapping.items()}}
# Literal aliases can be supported even when their canonical combining mark
# is absent. A composite-only unicode-range must still force the NFC branch.
f=TTFont(HERE/'707-whole.ttf',recalcTimestamp=False);old=f.getBestCmap()
literal_mapping={0x20:old[0x20],ord('A'):old[ord('A')],ord('Q'):old[ord('Q')],ord('X'):old[ord('X')],
                 0x341:old[0x301],0xc1:TTFont(source,recalcTimestamp=False).getBestCmap()[ord('Z')]}
for t in f['cmap'].tables:
    t.ensureDecompiled()
    if t.format in (4,12):t.cmap=literal_mapping.copy()
for r in f['name'].names:
    if r.nameID in (1,4,6,16):r.string='NormalizedPairLiteral721'.encode(r.getEncoding())
path=HERE/'721-literal.ttf';f.save(path,reorderTables=False)
check=TTFont(path,recalcTimestamp=False,checkChecksums=2);assert check.getBestCmap()==literal_mapping
manifest['fonts']['literal']={'path':path.name,'sha256':hashlib.sha256(path.read_bytes()).hexdigest(),
                            'sentinel':check['hmtx'][literal_mapping[ord('Q')]][0]*20/check['head'].unitsPerEm,
                            'cmap':{f'{cp:X}':check.getGlyphID(g) for cp,g in literal_mapping.items()}}
# CSS step 1.2 explicitly uses the canonical single character glyph. Shape
# that NFC input with HB: its font-aware normalization of original aliases
# can retain unsupported intermediate glyphs and is NOT this CSS algorithm.
# Explicit family contracts: named composite before installed, style/ranges
# are exercised separately by the unit suite. HB shapes the chosen runs.
cases=[('ordinary','XXX'),('direct','A\u0301XX'),('mark-singleton','A\u0341XX'),
       ('grave-singleton','A\u0340XX'),('base-singleton','\u212b\u0301XX'),
       ('both-singletons','\u212b\u0341XX'),('reordering','\u00c2\u0323XX'),
       ('greek-singleton','\u1f71\u0345XX'),('direct-nested','\u00c5\u0301XX')]
contracts=[(mode,name,text,False,False) for mode in ['named','installed'] for name,text in cases]
contracts += [('named','literal-pair','A\u0341XX',True,False),('named','canonical-range','A\u0341XX',True,True)]
for mode,name,text,literal,canonical_range in contracts:
        labels=['base']*len(text) if name=='ordinary' else ['literal' if literal else 'composite']*2+['base']*2
        offsets=[];offset=0
        for ch in text:offsets.append(offset);offset+=len(ch.encode())
        segments=[];i=0
        while i<len(text):
            end=i+1
            while end<len(text) and labels[end]==labels[i]:end+=1
            face=hb.Face((HERE/f'721-{labels[i]}.ttf').read_bytes());hf=hb.Font(face);hf.scale=(face.upem,face.upem)
            selected_text=ud.normalize('NFC',text[i:end]) if labels[i]=='composite' or (labels[i]=='literal' and canonical_range) else text[i:end]
            if labels[i]=='composite' or (labels[i]=='literal' and canonical_range):assert len(selected_text)==1
            b=hb.Buffer();b.add_codepoints(list(map(ord,selected_text)));b.direction='ltr';b.script='Grek' if name.startswith('greek') else 'Latn';b.language='und';hb.shape(hf,b)
            segments.extend([{'font':labels[i],'glyph':g.codepoint,'advance':p.x_advance*20/face.upem,
                              'x_offset':p.x_offset*20/face.upem,'y_offset':p.y_offset*20/face.upem,
                              'cluster':offsets[i+g.cluster]} for g,p in zip(b.glyph_infos,b.glyph_positions)])
            i=end
        pen=0;ink=[]
        for row in segments:
            ink.extend([pen+row['x_offset'],pen+row['x_offset']+(4 if row['advance']==0 else 20)]);pen+=row['advance']
        manifest['cases'].append({'name':mode+'-'+name,'mode':mode,'text':text,'literal':literal,'canonical_range':canonical_range,
                                  'nfc':[ord(c) for c in ud.normalize('NFC',text[:2])],
                                  'rows':segments,'advance':pen,'ink_extent':max(ink)-min(ink),'black_area':1216 if literal and not canonical_range else 1200})
(HERE/'721-normalized-pair-oracle.json').write_text(json.dumps(manifest,indent=2,ensure_ascii=False)+'\n')
print('fontTools',version,'Unicode',ud.unidata_version,'HarfBuzz',hb.version_string(),len(pairs),'canonical pairs,',len(manifest['cases']),'expected-run cases')
