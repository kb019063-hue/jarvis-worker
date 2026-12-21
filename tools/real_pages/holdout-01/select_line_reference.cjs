// Pinned Chromium geometry for orthogonal standalone controls, not the frozen H3 page.
const fs = require('node:fs/promises');
const puppeteer = require('puppeteer-core');
const chromium = require('@sparticuz/chromium');
const path = require('node:path');
(async () => {
  const browser = await puppeteer.launch({executablePath: await chromium.executablePath(),
    args: chromium.args.filter(a => a !== '--single-process'), headless: true});
  try {
    const version = await browser.version();
    if (version !== 'HeadlessChrome/131.0.6778.0') throw Error('unexpected browser: ' + version);
    const page = await browser.newPage();
    await page.setViewport({width:800,height:600,deviceScaleFactor:1});
    const dir = __dirname;
    await page.setContent(await fs.readFile(path.join(dir, 'select_line_probe.html'), 'utf8'));
    page.on('console', msg => console.log(msg.text()));
    await page.addScriptTag({content: await fs.readFile(path.join(dir, 'select_line_observe.js'), 'utf8')});
  } finally { await browser.close(); }
})().catch(e => {console.error(e); process.exitCode = 1});
