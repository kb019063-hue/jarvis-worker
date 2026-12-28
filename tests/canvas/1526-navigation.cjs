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
      window.test1526={f,x,y,
        savedSave:Object.getOwnPropertyDescriptor(Object.getPrototypeOf(x),'save').value,
        savedRestore:Object.getOwnPropertyDescriptor(Object.getPrototypeOf(x),'restore').value};
    }, kind);
    await page.evaluate(() => new Promise(resolve => {const f=window.test1526.f;f.onload=resolve;f.src='about:blank';}));
    console.log(kind+' navigation => '+await page.evaluate(kind => {
      const {x,y,savedSave,savedRestore}=window.test1526;
      const local=(kind==='html'?CanvasRenderingContext2D:OffscreenCanvasRenderingContext2D).prototype;
      x.fillStyle='#ff0000';
      savedSave.call(x);
      x.fillStyle='#0000ff';
      savedRestore.call(x);
      y.fillStyle='#ff0000';
      local.save.call(y);
      y.fillStyle='#0000ff';
      local.restore.call(y);
      return x.fillStyle+';'+y.fillStyle;
    },kind));
  }
  await browser.close();
})().catch(e=>{console.error(e);process.exit(1);});
