// Independent Chromium text-only probe. Usage: node button_text_reference.cjs OUTPUT.png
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
    await page.goto('file://' + path.join(__dirname, 'button_text_probe.html'), {waitUntil:'load'});
    const boxes = await page.$$eval('.sample', nodes => nodes.map(n => {
      const r = n.getBoundingClientRect(), s = getComputedStyle(n);
      return {text:n.textContent, box:[r.x,r.y,r.width,r.height], font:s.font, color:s.color};
    }));
    const client = await page.createCDPSession();
    await client.send('DOM.enable');
    await client.send('CSS.enable');
    const {root} = await client.send('DOM.getDocument');
    const {nodeId} = await client.send('DOM.querySelector', {nodeId:root.nodeId, selector:'.sample'});
    const {fonts} = await client.send('CSS.getPlatformFontsForNode', {nodeId});
    await page.screenshot({path:output});
    console.log(JSON.stringify({version:await browser.version(), boxes, fonts}, null, 2));
  } finally { await browser.close(); }
})().catch(error => {console.error(error);process.exitCode=1});
