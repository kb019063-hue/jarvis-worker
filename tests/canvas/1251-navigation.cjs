// Independent Chromium navigation control. First install the browser with
// tools/watch/chrome.sh, then set NODE_PATH=build/reference/node_modules and
// LD_LIBRARY_PATH=build/reference/lib/lib (using absolute paths).
const puppeteer = require('puppeteer-core');
const chromium = require('@sparticuz/chromium').default;
(async () => {
  const browser = await puppeteer.launch({executablePath: await chromium.executablePath(), args: chromium.args.filter(a => a !== '--single-process'), headless: true});
  const page = await browser.newPage();
  await page.setContent('<!doctype html><body></body>');
  for (const kind of ['html', 'off']) for (const method of ['rect', 'bezierCurveTo']) {
    await page.evaluate(({kind, method}) => {
      const f = document.createElement('iframe'); document.body.appendChild(f);
      const w = f.contentWindow;
      const create = () => (kind === 'html' ? w.document.createElement('canvas') : new w.OffscreenCanvas(32, 32)).getContext('2d');
      const x = create(), y = create();
      if (method === 'bezierCurveTo') { x.moveTo(2, 2); y.moveTo(2, 2); }
      window.test1251 = {f, x, y, saved: x[method], probe: x.isPointInStroke};
    }, {kind, method});
    await page.evaluate(() => new Promise(resolve => {
      const f = window.test1251.f; f.onload = resolve; f.src = 'about:blank';
    }));
    console.log(kind + ' ' + method + ' navigation => ' + await page.evaluate(({kind, method}) => {
      const {x, y, saved, probe} = window.test1251;
      const local = (kind === 'html' ? CanvasRenderingContext2D : OffscreenCanvasRenderingContext2D).prototype[method];
      const args = method === 'rect' ? [2,2,8,8] : [2,2,14,14,14,14];
      saved.apply(x, args); const a = probe.call(x, method === 'rect' ? 6 : 8, method === 'rect' ? 2 : 8);
      local.apply(y, args); const b = probe.call(y, method === 'rect' ? 6 : 8, method === 'rect' ? 2 : 8);
      return a + ',' + b;
    }, {kind, method}));
  }
  await browser.close();
})().catch(e => { console.error(e); process.exit(1); });
