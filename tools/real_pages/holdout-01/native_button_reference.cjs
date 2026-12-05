// Independent Chromium screenshot for native_button_probe.html.
// Usage: node native_button_reference.cjs OUTPUT.png
const path = require('node:path');
const puppeteer = require('puppeteer-core');
const chromium = require('@sparticuz/chromium');
const output = process.argv[2];
if (!output) throw Error('expected output PNG');
(async () => {
  const browser = await puppeteer.launch({executablePath:await chromium.executablePath(),
    args:chromium.args.filter(a => a !== '--single-process'),headless:true});
  try {
    const page = await browser.newPage();
    await page.setViewport({width:800,height:600,deviceScaleFactor:1});
    await page.goto('file://' + path.join(__dirname, 'native_button_probe.html'), {waitUntil:'load'});
    await page.screenshot({path:output});
    console.log(`native-button probe reference: ${await browser.version()} -> ${output}`);
  } finally { await browser.close(); }
})().catch(error => {console.error(error);process.exitCode=1});
