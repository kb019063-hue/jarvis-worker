// Cold-start page timing in the reference browser, one page one run.
//
//     node tools/bench/page_time.cjs --url http://127.0.0.1:8123/pep/pep-0008/ \
//          --runs 3 --shot build/bench-pages/pep.png --out build/bench-pages/pep.json
//
// Requires @sparticuz/chromium and puppeteer-core; the versions the rest of the
// repository uses are installed by `tools/reference/diff_reference.py`
// (`reference_root`), and `tools/bench/bench_pages.py` puts them in
// build/reference before it calls this file.
//
// What is measured: a fresh browser process, a fresh page at 800x600, the load
// event, and a screenshot of the viewport -- the same work `litebird
// --render-png` does for one page in one process. The reference is not reused
// between runs on purpose: a warm browser would flatter Chromium against an
// engine that has no warm mode, and the question this benchmark asks is what
// opening a page costs, not what a second page costs in a browser already up.
//
// `--warm` asks the other question, and only for context: one browser, a fresh
// page per run, the launch outside the window. It is what a second page costs
// a browser that is already running, and it is never the denominator of the
// ratio in bench_pages.py.
//
// Launch is inside the cold timing, as it is for the engine (a process start is
// part of opening a page). The package's own extraction of the browser binary
// is not: executablePath() is asked once, before the first run, because that is
// a file-system unpack and not a page load.

const fs = require('node:fs/promises');
const path = require('node:path');
const puppeteer = require('puppeteer-core');
const packaged = require('@sparticuz/chromium').default;

function arg(name, dflt) {
  const at = process.argv.indexOf('--' + name);
  return at >= 0 && process.argv[at + 1] !== undefined ? process.argv[at + 1] : dflt;
}

async function onePage(browser, url, width, height, shot) {
  const started = process.hrtime.bigint();
  const page = await browser.newPage();
  try {
    await page.setViewport({ width, height, deviceScaleFactor: 1 });
    await page.goto(url, { waitUntil: 'load', timeout: 60000 });
    await page.screenshot({ path: shot, type: 'png' });
  } finally {
    await page.close();
  }
  return Number(process.hrtime.bigint() - started) / 1e6;
}

async function main() {
  const url = arg('url');
  const runs = Number(arg('runs', '3'));
  const width = Number(arg('width', '800'));
  const height = Number(arg('height', '600'));
  const warm = process.argv.includes('--warm');
  const shot = path.resolve(arg('shot', 'build/bench-pages/page.png'));
  const out = path.resolve(arg('out', 'build/bench-pages/page.json'));
  if (!url) throw new Error('--url <url> is required');
  if (!Number.isInteger(runs) || runs < 1) throw new Error('--runs must be a positive integer');
  await fs.mkdir(path.dirname(shot), { recursive: true });
  await fs.mkdir(path.dirname(out), { recursive: true });

  const executablePath = await packaged.executablePath();
  const args = packaged.args.filter((value) => value !== '--single-process');
  const times = [];
  const versions = new Set();

  if (warm) {
    const browser = await puppeteer.launch({ executablePath, args, headless: true });
    try {
      versions.add(await browser.version());
      for (let run = 0; run < runs; run++) {
        times.push(await onePage(browser, url, width, height, shot));
      }
    } finally {
      await browser.close();
    }
  } else {
    for (let run = 0; run < runs; run++) {
      const started = process.hrtime.bigint();
      const browser = await puppeteer.launch({ executablePath, args, headless: true });
      try {
        versions.add(await browser.version());
        await onePage(browser, url, width, height, shot);
      } finally {
        await browser.close();
      }
      times.push(Number(process.hrtime.bigint() - started) / 1e6);
    }
  }

  times.sort((a, b) => a - b);
  const median = times.length % 2 ? times[(times.length - 1) / 2]
                                  : (times[times.length / 2 - 1] + times[times.length / 2]) / 2;
  const shotBytes = (await fs.stat(shot)).size;
  const result = {
    url,
    warm,
    runs,
    milliseconds: times,
    median_ms: Number(median.toFixed(1)),
    min_ms: Number(times[0].toFixed(1)),
    max_ms: Number(times[times.length - 1].toFixed(1)),
    screenshot_bytes: shotBytes,
    version: [...versions][0] || 'unknown',
  };
  await fs.writeFile(out, JSON.stringify(result, null, 2) + '\n');
  process.stdout.write(JSON.stringify(result) + '\n');
}

main().catch((error) => {
  // Puppeteer's failures are not always Error objects: String(them) is
  // "[object Object]", which is what a caller saw when a launch failed
  // (Junco, 10 December 2026). Say the message, the stack, or the JSON.
  let text;
  if (error && error.message) {
    text = error.message + (error.stack ? '\n' + error.stack : '');
  } else {
    try { text = JSON.stringify(error); } catch { text = String(error); }
  }
  process.stderr.write(text + '\n');
  process.exit(1);
});
