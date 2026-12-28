// The frozen H3 page only: actual input, screenshots and reference rectangles.
// Usage: node h3_reference_regions.cjs H3_CAPTURE_DIR OUTPUT_DIRECTORY
const fs = require('node:fs/promises');
const path = require('node:path');
const puppeteer = require('puppeteer-core');
const chromium = require('@sparticuz/chromium');
const [root, out] = process.argv.slice(2);
if (!root || !out) throw Error('expected H3 capture directory and output directory');
const revision = 'a2c57197c219bd1c87d48aa901f4c2a24b249658';
const selectors = ['#favDialog', '#favAnimal', '#cancel', '#favDialog button[type=submit]',
                   'label[for=favAnimal]', '#updateDetails'];
(async () => {
  if (await fs.readFile(path.join(root, '.revision'), 'utf8') !== revision) throw Error('wrong revision');
  await fs.mkdir(out, {recursive: true});
  const browser = await puppeteer.launch({executablePath: await chromium.executablePath(),
    args: chromium.args.filter(a => a !== '--single-process'), headless: true});
  try {
    const page = await browser.newPage();
    await page.setViewport({width:800,height:600,deviceScaleFactor:1});
    await page.setBypassServiceWorker(true);
    await page.setRequestInterception(true);
    page.on('request', async request => {
      try {
        if (request.url() !== 'http://snapshot.test/htmldialogelement-basic/index.html') return request.abort();
        return await request.respond({status:200, contentType:'text/html; charset=utf-8',
          body:await fs.readFile(path.join(root, 'htmldialogelement-basic/index.html'))});
      } catch (e) { if (!request.isInterceptResolutionHandled()) await request.abort(); }
    });
    await page.goto('http://snapshot.test/htmldialogelement-basic/index.html', {waitUntil:'networkidle2'});
    const shot = stage => page.screenshot({path:path.join(out, `H3-ref-${stage}.png`)});
    if (await page.$eval('#favDialog', d => d.open)) throw Error('dialog initially open');
    await shot('before');
    await page.click('#updateDetails');
    if (!await page.$eval('#favDialog', d => d.open)) throw Error('dialog failed to open');
    await shot('open');
    const boxes = await page.evaluate(selectors => Object.fromEntries(selectors.map(s => {
      const r = document.querySelector(s).getBoundingClientRect(); return [s, [r.left,r.top,r.right,r.bottom]];
    })), selectors);
    await page.click('#cancel');
    const ok = await page.evaluate(() => !document.querySelector('#favDialog').open &&
      document.querySelector('#favDialog').returnValue === 'animalNotChosen' && document.activeElement.id === 'updateDetails');
    if (!ok) throw Error('cancel/returnValue/focus check failed');
    await shot('after');
    await fs.writeFile(path.join(out, 'h3-regions.json'), JSON.stringify(boxes, null, 2) + '\n');
    console.log(`H3 interaction passed; ${await browser.version()}; rectangles and three frames in ${out}`);
  } finally { await browser.close(); }
})().catch(e => {console.error(e); process.exitCode = 1});
