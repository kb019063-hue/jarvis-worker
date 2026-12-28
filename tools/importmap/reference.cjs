// Load each import-map probe page in the reference browser (Chromium,
// build/reference) and print one `IMAP <case> <json>` line per page.
// Run with NODE_PATH=build/reference/node_modules (and
// LD_LIBRARY_PATH=build/reference/lib/lib when that directory exists).
const puppeteer = require('puppeteer-core');
const packaged = require('@sparticuz/chromium').default;
(async () => {
  const pairs = process.argv.slice(2);  // each argument is `name=url`
  const browser = await puppeteer.launch({
    executablePath: await packaged.executablePath(),
    args: packaged.args.filter((a) => a !== '--single-process'),
    headless: true,
  });
  try {
    for (const pair of pairs) {
      const eq = pair.indexOf('=');
      const name = pair.slice(0, eq);
      const url = pair.slice(eq + 1);
      let answer;
      const page = await browser.newPage();
      try {
        await page.goto(url, { waitUntil: 'networkidle0', timeout: 20000 });
        answer = await page.evaluate(() =>
          window.__R === undefined ? JSON.stringify({ err: 1 }) : JSON.stringify({ v: window.__R }));
      } catch (e) {
        answer = JSON.stringify({ error: String(e && e.message ? e.message : e).slice(0, 120) });
      }
      await page.close();
      console.log('IMAP ' + name + ' ' + answer);
    }
  } finally {
    await browser.close();
  }
})().catch((e) => { console.error(e && e.stack ? e.stack : String(e)); process.exit(1); });
