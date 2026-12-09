#!/usr/bin/env python3
"""Real Chromium/main/candidate ink trial, independent of HB expected answers.

Materializes its own pages from text/fonts, without HB expected metrics.
Browser screenshots capture the complete page (not a clipped text advance box).
Normalized black-pixel shape/area/extent, not baseline placement, is tested.
The real CLI host configures only existing public font fallback APIs.
Requires Pillow11.3.0 to decode Chromium RGB and engine RGBA PNGs.
"""
import argparse
import base64
import html
import hashlib
import json
import os
from pathlib import Path
import subprocess
import sys
ROOT=Path(__file__).resolve().parents[2]
sys.path[:0]=[str(ROOT/'tools/conformance'),str(ROOT/'tools/selectors'),str(ROOT/'tools/reference')]
from PIL import Image
from diff_selectors import reference_root

def signature(path):
    with Image.open(path) as image:
        rgba=image.convert('RGBA');width=rgba.width
        points=[(i%width,i//width) for i,pixel in enumerate(rgba.getdata()) if pixel==(0,0,0,255)]
    xmin=min((x for x,y in points),default=0);ymax=max((y for x,y in points),default=0)
    digest=hashlib.sha256(';'.join(f'{x}:{y}' for x,y in sorted((x-xmin,ymax-y) for x,y in points)).encode()).hexdigest()
    return [len(points),max((x for x,y in points),default=xmin-1)-xmin+1,digest]

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--before',default='build/977-cli-main');p.add_argument('--after',default='build/977-cli')
    a=p.parse_args()
    oracle=json.loads((ROOT/'tests/font/977-ignorable-oracle.json').read_text())
    cases=[c for c in oracle['cases'] if c['public'] and c['cli']]
    out=ROOT/'build/977-browser-ink';out.mkdir(parents=True,exist_ok=True)
    pages=out/'pages';pages.mkdir(parents=True,exist_ok=True)
    css=''
    for label in oracle['fonts']:
        data=base64.b64encode((ROOT/f'tests/font/977-{label}.ttf').read_bytes()).decode()
        css+='@font-face{font-family:f'+label+';src:url(data:font/ttf;base64,'+data+')}'
    config=[]
    for c in cases:
        page=pages/(c['name']+'.html')
        page.write_text('<!doctype html><meta charset=utf-8><style>body{margin:30px;background:white}'+css+'div{font-size:20px;line-height:60px;color:black}</style><div style="font-family:f'+c['font']+'">'+html.escape(c['text'])+'</div>')
        config.append({'name':c['name'],'url':page.as_uri(),'png':str(out/(c['name']+'-chrome.png'))})
    ref=ROOT/'build/reference'
    version=reference_root(str(ref));assert version,'reference browser unavailable'
    print('Reference Chromium',version,flush=True)
    config_path=out/'cases.json';config_path.write_text(json.dumps(config))
    driver=out/'capture.cjs';driver.write_text('''const fs=require('fs'); const puppeteer=require('puppeteer-core'); const chromium=require('@sparticuz/chromium').default;
(async()=>{const browser=await puppeteer.launch({executablePath:await chromium.executablePath(),args:chromium.args.filter(a=>a!=='--single-process'),headless:true});
const page=await browser.newPage();await page.setViewport({width:800,height:600,deviceScaleFactor:1});
for(const c of JSON.parse(fs.readFileSync(process.argv[2],'utf8'))){await page.goto(c.url,{waitUntil:'load'});await page.evaluate(()=>document.fonts.ready);await page.screenshot({path:c.png});}
await browser.close();})().catch(e=>{console.error(e);process.exit(1)});
''')
    env=os.environ.copy();env['NODE_PATH']=str(Path(ref)/'node_modules')
    env['LD_LIBRARY_PATH']=str(Path(ref)/'lib/lib')+(':'+env['LD_LIBRARY_PATH'] if env.get('LD_LIBRARY_PATH') else '')
    subprocess.run(['node',str(driver),str(config_path)],cwd=ROOT,env=env,check=True,timeout=300)
    mended=lost=old_wrong=new_wrong=0;answers=[]
    for c in cases:
        name=c['name'];page=pages/(name+'.html')
        reference=signature(out/(name+'-chrome.png'));got={}
        for kind,binary in [('main',a.before),('now',a.after)]:
            png=out/(name+'-'+kind+'.png')
            subprocess.run([str(Path(binary).resolve()),'0','--render-png',str(png),str(page)],check=True,capture_output=True,timeout=30)
            got[kind]=signature(png)
        old=got['main']==reference;new=got['now']==reference
        mended+=not old and new;lost+=old and not new;old_wrong+=not old;new_wrong+=not new
        answers.append({'name':name,'chromium':reference,**got})
        print(f'{name}: '+('LOST' if old and not new else 'MENDED' if new and not old else 'SAME-RIGHT' if new else 'SAME-WRONG')+f' chrome={reference[:2]} main={got["main"][:2]} now={got["now"][:2]}',flush=True)
    (out/'answers.json').write_text(json.dumps(answers,indent=2)+'\n')
    print(f'Browser ink: {len(cases)} cases, main {old_wrong} wrong, now {new_wrong} wrong; {mended} mended, {lost} LOST',flush=True)
    return bool(lost)
if __name__=='__main__':raise SystemExit(main())
