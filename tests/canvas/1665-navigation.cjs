// After tools/watch/chrome.sh installs Chromium, run with absolute NODE_PATH
// to build/reference/node_modules and LD_LIBRARY_PATH to build/reference/lib/lib.
const puppeteer = require('puppeteer-core');
const chromium = require('@sparticuz/chromium').default;
(async () => {
  const browser = await puppeteer.launch({executablePath: await chromium.executablePath(), args: chromium.args.filter(a => a !== '--single-process'), headless: true});
  const page = await browser.newPage(); await page.setContent('<!doctype html><body></body>');
  for (const kind of ['html', 'off']) {
    await page.evaluate(kind => {
      const f = document.createElement('iframe'); document.body.appendChild(f); const w = f.contentWindow;
      const create = () => (kind === 'html' ? w.document.createElement('canvas') : new w.OffscreenCanvas(32, 32)).getContext('2d');
      const x = create(), y = create();
      for (const c of [x, y]) { c.shadowColor = 'red'; c.shadowBlur = 7; c.shadowOffsetX = 3; c.shadowOffsetY = 4; }
      const proto = Object.getPrototypeOf(x);
      window.test1665 = { f, x, y,
        blurSet: Object.getOwnPropertyDescriptor(proto, 'shadowBlur').set,
        colorSet: Object.getOwnPropertyDescriptor(proto, 'shadowColor').set,
        colorGet: Object.getOwnPropertyDescriptor(proto, 'shadowColor').get };
    }, kind);
    await page.evaluate(() => new Promise(resolve => { const f = window.test1665.f; f.onload = resolve; f.src = 'about:blank'; }));
    console.log(kind + ' navigation => ' + await page.evaluate(kind => {
      const { x, y, blurSet, colorSet, colorGet } = window.test1665;
      const local = (kind === 'html' ? CanvasRenderingContext2D : OffscreenCanvasRenderingContext2D).prototype;
      let thrown = 'none';
      try { blurSet.call(x, Symbol('s')); } catch (e) { thrown = e.name; }
      blurSet.call(x, 9);
      Object.getOwnPropertyDescriptor(local, 'shadowColor').set.call(y, 'rgb(1, 2, 3)');
      try { colorSet.call(y, Symbol('s')); } catch (e) { thrown += '/' + e.name; }
      const read = c => [colorGet.call(c), c.shadowBlur, c.shadowOffsetX, c.shadowOffsetY].join(',');
      return read(x) + ';' + read(y) + ';thrown=' + thrown;
    }, kind));
  }
  await browser.close();
})().catch(e => { console.error(e); process.exit(1); });
