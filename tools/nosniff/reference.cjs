// Load the nosniff matrix page in the reference browser (Chromium, the
// version build/reference holds) and print the page's answers as one JSON
// line on stdout. Run with NODE_PATH=build/reference/node_modules (and
// LD_LIBRARY_PATH=build/reference/lib/lib when that directory exists).
const puppeteer = require('puppeteer-core');
const packaged = require('@sparticuz/chromium').default;
(async () => {
  const url = process.argv[2];
  const browser = await puppeteer.launch({
    executablePath: await packaged.executablePath(),
    args: packaged.args.filter((a) => a !== '--single-process'),
    headless: true,
  });
  try {
    const page = await browser.newPage();
    await page.goto(url, { waitUntil: 'networkidle0', timeout: 20000 });
    const answers = await page.evaluate(() => {
      const ids = window.__IDS || [];
      const out = {};
      for (const id of ids) {
        if (id.charAt(0) === 's') {
          const el = document.getElementById(id);
          out[id] = el && getComputedStyle(el).color === 'rgb(1, 2, 3)' ? 1 : 0;
        } else {
          out[id] = window.__R && window.__R[id] ? 1 : 0;
        }
      }
      return out;
    });
    console.log('MATRIX ' + JSON.stringify(answers));
  } finally {
    await browser.close();
  }
})().catch((e) => { console.error(e && e.stack ? e.stack : String(e)); process.exit(1); });
