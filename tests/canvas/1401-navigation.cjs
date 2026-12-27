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
      const x=create(),y=create();
      for (const c of [x,y]) { c.fillStyle='#ff0000'; c.fillRect(0,0,4,4); c.globalAlpha=0.5; }
      window.test1401={f,x,y,saved:x.reset};
    }, kind);
    await page.evaluate(() => new Promise(resolve => {const f=window.test1401.f;f.onload=resolve;f.src='about:blank';}));
    console.log(kind+' navigation => '+await page.evaluate(kind => {
      const {x,y,saved}=window.test1401;
      const local=(kind==='html'?CanvasRenderingContext2D:OffscreenCanvasRenderingContext2D).prototype.reset;
      saved.call(x);local.call(y);
      const px=c=>c.globalAlpha+','+c.getImageData(1,1,1,1).data.join(',');
      return px(x)+';'+px(y);
    },kind));
  }
  await browser.close();
})().catch(e=>{console.error(e);process.exit(1);});
