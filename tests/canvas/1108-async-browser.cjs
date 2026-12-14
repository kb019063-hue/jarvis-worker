// Run a preserved asynchronous page, waiting for its sentinel rather than
// returning the synchronous prefix as chrome.sh's synchronous driver would.
// NODE_PATH=build/reference/node_modules node THIS PAGE SCRIPT SENTINEL
const fs = require('node:fs');
const puppeteer = require('puppeteer-core');
const packaged = require('@sparticuz/chromium').default;
(async () => {
  const browser = await puppeteer.launch({executablePath: await packaged.executablePath(),
    args: packaged.args.filter(a => a !== '--single-process'), headless: true});
  try {
    const page = await browser.newPage();
    const errors = [];
    page.on('pageerror', e => errors.push(String(e)));
    await page.setContent(fs.readFileSync(process.argv[2], 'utf8'), {waitUntil: 'load'});
    const code = fs.readFileSync(process.argv[3], 'utf8');
    if (!code.startsWith('function OUT(s) { console.log(s); }\n')) throw new Error('Missing OUT header');
    await page.evaluate('window.__1108Output = []; (() => { const OUT = s => window.__1108Output.push(String(s));\n' +
      code.replace(/^function OUT\(s\) \{ console\.log\(s\); \}\n/, '') + '\n})();');
    await page.waitForFunction(sentinel => window.__1108Output.includes(sentinel),
      {timeout: 20000}, process.argv[4]);
    if (errors.length) throw new Error(errors.join('\n'));
    console.log((await page.evaluate(() => window.__1108Output)).join('\n'));
  } finally { await browser.close(); }
})().catch(e => { console.error(e); process.exitCode = 1; });
