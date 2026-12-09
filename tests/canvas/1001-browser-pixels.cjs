// Used by check_1001.py; dependencies are installed by tools/watch/chrome.sh.
const fs = require('fs');
const puppeteer = require('puppeteer-core');
const chromium = require('@sparticuz/chromium').default;
(async () => {
    const browser = await puppeteer.launch({executablePath: await chromium.executablePath(), args: chromium.args.filter(a => a !== '--single-process'), headless: true});
    try {
        const page = await browser.newPage();
        await page.setViewport({width: 240, height: 120, deviceScaleFactor: 1});
        await page.setContent(fs.readFileSync(process.argv[2], 'utf8'), {waitUntil:'load'});
        await page.screenshot({path:process.argv[3]});
        console.log('reference browser ' + await browser.version());
    } finally { await browser.close(); }
})().catch(e => {console.error(e);process.exit(1);});
