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
      const x=create(),y=create();x.moveTo(2,2);y.moveTo(2,2);window.test1282={f,x,y,saved:x.arcTo,probe:x.isPointInStroke,D:w.DOMException};
    }, kind);
    await page.evaluate(() => new Promise(resolve => {const f=window.test1282.f;f.onload=resolve;f.src='about:blank';}));
    console.log(kind+' navigation => '+await page.evaluate(kind => {
      const {x,y,saved,probe,D}=window.test1282;const local=(kind==='html'?CanvasRenderingContext2D:OffscreenCanvasRenderingContext2D).prototype.arcTo;
      saved.call(x,16,2,16,16,5);local.call(y,16,2,16,16,5);let error='none';
      try{saved.call(x,16,2,16,16,-1);}catch(e){error=e.name+','+(e instanceof D);}
      return probe.call(x,8,2)+','+probe.call(y,8,2)+','+error;
    },kind));
  }
  await browser.close();
})().catch(e=>{console.error(e);process.exit(1);});
