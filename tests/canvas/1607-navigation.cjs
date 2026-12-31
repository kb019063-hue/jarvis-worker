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
      w.document.documentElement.style.cssText='font-size:40px;font-family:serif;line-height:50px;';
      w.document.body.style.cssText='font-family:monospace;font-size:20px;line-height:30px;';
      const create=()=> (kind==='html'?w.document.createElement('canvas'):new w.OffscreenCanvas(32,32)).getContext('2d');
      const x=create(),y=create();
      for (const c of [x,y]) c.font='10px sans-serif';
      window.test1607={f,x,y,saved:Object.getOwnPropertyDescriptor(Object.getPrototypeOf(x),'font').set};
    }, kind);
    await page.evaluate(() => new Promise(resolve => {const f=window.test1607.f;f.onload=resolve;f.src='about:blank';}));
    console.log(kind+' navigation => '+await page.evaluate(kind => {
      const {x,y,saved}=window.test1607;
      const local=(kind==='html'?CanvasRenderingContext2D:OffscreenCanvasRenderingContext2D).prototype;
      saved.call(x,'2ch monospace');
      Object.getOwnPropertyDescriptor(local,'font').set.call(y,'1rem serif');
      return x.font+';'+y.font;
    },kind));
  }
  await browser.close();
})().catch(e=>{console.error(e);process.exit(1);});
