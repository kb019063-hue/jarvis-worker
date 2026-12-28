// Run the same asynchronous questions as Litebird's --run-js, against Chromium.
// NODE_PATH=build/reference/node_modules LD_LIBRARY_PATH=build/reference/lib/lib node tests/dom/1489-chromium.cjs
const fs = require('node:fs');
const puppeteer = require('puppeteer-core');
const chromium = require('@sparticuz/chromium').default;
(async () => {
  const browser = await puppeteer.launch({executablePath: await chromium.executablePath(),
    args: chromium.args.filter(a => a !== '--single-process'), headless: true});
  try {
    const page = await browser.newPage();
    page.on('console', msg => console.log(msg.text()));
    await page.evaluate(fs.readFileSync('tests/dom/1489-offscreen-context.js', 'utf8'));
  } finally { await browser.close(); }
})().catch(e => { console.error(e); process.exit(1); });
