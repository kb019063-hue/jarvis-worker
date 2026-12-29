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
      window.test1544={f,x,y,
        saved:Object.getOwnPropertyDescriptor(Object.getPrototypeOf(x),'textAlign').set,
        savedBase:Object.getOwnPropertyDescriptor(Object.getPrototypeOf(x),'textBaseline').set};
    }, kind);
    await page.evaluate(() => new Promise(resolve => {const f=window.test1544.f;f.onload=resolve;f.src='about:blank';}));
    console.log(kind+' navigation => '+await page.evaluate(kind => {
      const {x,y,saved,savedBase}=window.test1544;
      const local=(kind==='html'?CanvasRenderingContext2D:OffscreenCanvasRenderingContext2D).prototype;
      saved.call(x,'right');
      Object.getOwnPropertyDescriptor(local,'textBaseline').set.call(y,'bottom');
      savedBase.call(x,'bogus');
      return x.textAlign+';'+y.textBaseline+';'+x.textBaseline;
    },kind));
  }
  await browser.close();
})().catch(e=>{console.error(e);process.exit(1);});
