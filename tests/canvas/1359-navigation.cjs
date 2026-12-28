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
      const d=Object.getOwnPropertyDescriptor(Object.getPrototypeOf(x),'lineDashOffset');
      window.test1359={f,x,y,savedGet:d.get,savedSet:d.set,E:w.TypeError};
    }, kind);
    await page.evaluate(() => new Promise(resolve => {const f=window.test1359.f;f.onload=resolve;f.src='about:blank';}));
    console.log(kind+' navigation => '+await page.evaluate(kind => {
      const {x,y,savedGet,savedSet,E}=window.test1359;
      const local=Object.getOwnPropertyDescriptor((kind==='html'?CanvasRenderingContext2D:OffscreenCanvasRenderingContext2D).prototype,'lineDashOffset');
      savedSet.call(x,3);local.set.call(y,5);
      let error='none';
      try{savedSet.call(x,Symbol());}catch(e){error=e.name+','+(e instanceof E);}
      return savedGet.call(x)+','+y.lineDashOffset+','+error;
    },kind));
  }
  await browser.close();
})().catch(e=>{console.error(e);process.exit(1);});
