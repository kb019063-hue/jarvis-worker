// Measures every named element's content box with the reference engine.
//
//     node tools/reference/reference_boxes.cjs --corpus tests/reference/corpus \
//          --out build/reference/boxes.json
//
// One page at a time, in its own browser context, at the viewport the engine
// renders at (800x600, device scale 1). Writes JSON; the comparisons, the
// ledger and the floor live in tools/reference/diff_reference.py, which is
// what CI runs.
//
// Why the content box and not the border box: getBoundingClientRect() answers
// the border box, and `--dump-layout` prints `dimensions.content` — the two
// are different rectangles for any element with a border or padding. The
// reference side subtracts the border and padding it reads from
// getComputedStyle, so both sides answer for the same four numbers. Nothing
// here trusts the engine to describe its own box.
//
// Why a second pass with transforms killed: a transform moves
// getBoundingClientRect() and does not move the layout, so a page that uses
// one would be reported as a layout difference when the engine is right. The
// second measurement runs with `transform: none` on everything, which is what
// a layout comparison should ask for. Both passes are written out, so the
// harness can be seen to need the second one (diff_reference.py checks that the
// two differ on the transform page and agree everywhere else).

const fs = require('node:fs/promises');
const path = require('node:path');
const puppeteer = require('puppeteer-core');
const packaged = require('@sparticuz/chromium').default;

const VIEWPORT = {width: 800, height: 600, deviceScaleFactor: 1};

function arg(name, dflt) {
  const i = process.argv.indexOf('--' + name);
  return i >= 0 && process.argv[i + 1] ? process.argv[i + 1] : dflt;
}

const MEASURE = () => {
  const px = (v) => { const n = parseFloat(v); return Number.isFinite(n) ? n : 0; };
  const round = (v) => Math.round(v * 1000) / 1000;
  const boxes = {};
  for (const el of document.querySelectorAll('[id]')) {
    const cs = getComputedStyle(el);
    const r = el.getBoundingClientRect();
    // display:contents and display:none give no box of their own: the rect is
    // empty and stays empty, so record the fact rather than a 0x0 box.
    const noBox = cs.display === 'none' || cs.display === 'contents';
    const bl = px(cs.borderLeftWidth), br = px(cs.borderRightWidth);
    const bt = px(cs.borderTopWidth), bb = px(cs.borderBottomWidth);
    const pl = px(cs.paddingLeft), pr = px(cs.paddingRight);
    const pt = px(cs.paddingTop), pb = px(cs.paddingBottom);
    boxes[el.id] = {
      x: round(r.x + bl + pl),
      y: round(r.y + bt + pt),
      w: round(Math.max(0, r.width - bl - br - pl - pr)),
      h: round(Math.max(0, r.height - bt - bb - pt - pb)),
      display: cs.display,
      tag: el.tagName.toLowerCase(),
      box: noBox ? 'none' : 'content',
    };
  }
  // What the reference's own text metrics are. A font-dependent page's y and
  // height move when the host's fonts move; the ledger records the probe so a
  // later reader can tell a font change from a layout change.
  const probe = document.createElement('span');
  probe.style.cssText = 'position:absolute;left:0;top:0;font:16px "DejaVu Sans",sans-serif;white-space:pre';
  probe.textContent = 'Hamburgefonstiv';
  document.body.appendChild(probe);
  const font_probe = Math.round(probe.getBoundingClientRect().width * 1000) / 1000;
  probe.remove();
  return {
    cw: document.documentElement.clientWidth,
    ch: document.documentElement.clientHeight,
    sx: window.scrollX, sy: window.scrollY,
    dpr: window.devicePixelRatio,
    font_probe,
    boxes,
  };
};

async function main() {
  const corpus = path.resolve(arg('corpus', 'tests/reference/corpus'));
  const out = path.resolve(arg('out', 'build/reference/boxes.json'));
  const pages = (await fs.readdir(corpus)).filter((f) => f.endsWith('.html')).sort();
  if (!pages.length) throw new Error(`no .html pages in ${corpus}`);

  const browser = await puppeteer.launch({
    executablePath: await packaged.executablePath(),
    args: packaged.args.filter((a) => a !== '--single-process'),
    headless: true,
  });
  const result = {reference: 'chromium', version: 'unknown', viewport: VIEWPORT, pages: {}};
  try {
    result.version = (await browser.version()).replace(/^HeadlessChrome\//, '');
    for (const file of pages) {
      const name = file.replace(/\.html$/, '');
      const ctx = await browser.createBrowserContext();
      const page = await ctx.newPage();
      const entry = {page: file};
      try {
        await page.setViewport(VIEWPORT);
        await page.goto('file://' + path.join(corpus, file), {waitUntil: 'load', timeout: 20000});
        await page.evaluate(() => new Promise((r) => requestAnimationFrame(() => requestAnimationFrame(r))));
        const authored = await page.evaluate(MEASURE);
        // The second pass: the same page with every transform taken away, so
        // what is compared is layout and not paint.
        const tag = await page.addStyleTag({content: '*,*::before,*::after{transform:none!important}'});
        const layout = await page.evaluate(MEASURE);
        await page.evaluate((el) => el.remove(), tag);
        Object.assign(entry, layout);
        entry.authored = authored;
      } catch (error) {
        // A page the reference cannot read is refused, not counted as a
        // difference; the runner prints why.
        entry.error = String(error && error.message ? error.message : error);
      } finally {
        await ctx.close();
      }
      result.pages[name] = entry;
      process.stderr.write(`  ${name}: ${entry.error ? 'ERROR' : Object.keys(entry.boxes).length + ' boxes'}\n`);
    }
  } finally {
    await browser.close();
  }
  await fs.mkdir(path.dirname(out), {recursive: true});
  await fs.writeFile(out, JSON.stringify(result, null, 1) + '\n');
  process.stderr.write(`  ${Object.keys(result.pages).length} pages, Chromium ${result.version} -> ${out}\n`);
}

main().catch((error) => { console.error(error && error.stack ? error.stack : String(error)); process.exit(1); });
