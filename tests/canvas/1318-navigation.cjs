// After tools/watch/chrome.sh installs Chromium, run with absolute NODE_PATH
// to build/reference/node_modules and LD_LIBRARY_PATH to build/reference/lib/lib.
const puppeteer = require('puppeteer-core');
const chromium = require('@sparticuz/chromium').default;
(async () => {
  const browser = await puppeteer.launch({executablePath: await chromium.executablePath(), args: chromium.args.filter(a => a !== '--single-process'), headless: true});
  const page = await browser.newPage(); await page.setContent('<!doctype html><body></body>');
  for (const kind of ['html', 'off']) {
    await page.evaluate(kind => {
      const f=document.createElement('iframe');document.body.appendChild(f);const w=f.contentWindow;
      const create=()=> (kind==='html'?w.document.createElement('canvas'):new w.OffscreenCanvas(32,32)).getContext('2d');
      const x=create(),y=create();window.test1318={f,x,y,saved:x.roundRect,probe:x.isPointInStroke,R:w.RangeError};
    }, kind);
    await page.evaluate(() => new Promise(resolve => {const f=window.test1318.f;f.onload=resolve;f.src='about:blank';}));
    console.log(kind+' navigation => '+await page.evaluate(kind => {
      const {x,y,saved,probe,R}=window.test1318;const local=(kind==='html'?CanvasRenderingContext2D:OffscreenCanvasRenderingContext2D).prototype.roundRect;
      saved.call(x,2,2,12,12,2);local.call(y,2,2,12,12,2);let error='none';
      try{saved.call(x,2,2,12,12,-1);}catch(e){error=e.name+','+(e instanceof R);}
      return probe.call(x,8,2)+','+probe.call(y,8,2)+','+error;
    },kind));
  }
  await browser.close();
})().catch(e=>{console.error(e);process.exit(1);});
