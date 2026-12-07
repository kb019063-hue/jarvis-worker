// Chromium reference for fractional_size_probe.html. Usage: node fractional_size_reference.cjs OUTPUT.png
const path = require('node:path');
const puppeteer = require('puppeteer-core');
const chromium = require('@sparticuz/chromium');
if (!process.argv[2]) throw Error('expected output PNG');
(async () => {
  const browser = await puppeteer.launch({executablePath:await chromium.executablePath(),
    args:chromium.args.filter(a => a !== '--single-process'),headless:true});
  try {
    const page = await browser.newPage();
    await page.setViewport({width:800,height:600,deviceScaleFactor:1});
    await page.goto('file://' + path.join(__dirname, 'fractional_size_probe.html'), {waitUntil:'load'});
    await page.screenshot({path:process.argv[2]});
    console.log(`fractional-size probe: ${await browser.version()}`);
  } finally { await browser.close(); }
})().catch(e => {console.error(e);process.exitCode=1});
