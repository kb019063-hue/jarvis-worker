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
      const capDesc=Object.getOwnPropertyDescriptor(Object.getPrototypeOf(x),'lineCap');
      const joinDesc=Object.getOwnPropertyDescriptor(Object.getPrototypeOf(x),'lineJoin');
      const miterDesc=Object.getOwnPropertyDescriptor(Object.getPrototypeOf(x),'miterLimit');
      window.test1580={f,x,y,savedCap:capDesc.set,savedJoin:joinDesc.set,savedMiter:miterDesc.set};
    }, kind);
    await page.evaluate(() => new Promise(resolve => {const f=window.test1580.f;f.onload=resolve;f.src='about:blank';}));
    console.log(kind+' navigation => '+await page.evaluate(kind => {
      const {x,y,savedCap,savedJoin,savedMiter}=window.test1580;
      const local=(kind==='html'?CanvasRenderingContext2D:OffscreenCanvasRenderingContext2D).prototype;
      savedCap.call(x,'square');
      Object.getOwnPropertyDescriptor(local,'lineJoin').set.call(y,'bevel');
      savedMiter.call(x,4);
      Object.getOwnPropertyDescriptor(local,'miterLimit').set.call(y,1);
      savedJoin.call(x,'bogus');
      return x.lineCap+';'+y.lineJoin+';'+x.miterLimit+';'+y.miterLimit+';'+x.lineJoin;
    },kind));
  }
  await browser.close();
})().catch(e=>{console.error(e);process.exit(1);});
