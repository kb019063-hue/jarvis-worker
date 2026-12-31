// After tools/watch/chrome.sh installs Chromium, set NODE_PATH and LD_LIBRARY_PATH
// as in tests/canvas/1318-navigation.cjs and run this file with node.
const puppeteer = require('puppeteer-core');
const chromium = require('@sparticuz/chromium').default;
(async () => {
  const browser = await puppeteer.launch({executablePath: await chromium.executablePath(), args: chromium.args.filter(a => a !== '--single-process'), headless: true});
  const page = await browser.newPage(); await page.setContent('<!doctype html><body></body>');
  for (const kind of ['html', 'off']) {
    await page.evaluate(kind => {
      const f=document.createElement('iframe'); document.body.appendChild(f); const w=f.contentWindow;
      const c=kind==='html'?w.document.createElement('canvas'):new w.OffscreenCanvas(32,32);
      const x=c.getContext('2d'); x.rect(2,2,12,12); window.test1724={f,x};
    },kind);
    const before=await page.evaluate(() => window.test1724.x.isPointInStroke(8,2));
    await page.evaluate(() => new Promise(resolve => {const f=window.test1724.f;f.onload=resolve;f.src='about:blank';}));
    const after=await page.evaluate(() => window.test1724.x.isPointInStroke(8,2));
    console.log(kind+' navigation => '+before+','+after);
  }
  await browser.close();
})().catch(e=>{console.error(e);process.exit(1);});
