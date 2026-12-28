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
// `--frames N` asks a third question, of the page and not of the opening: the
// page's own work per animation frame, timed from inside every
// requestAnimationFrame callback (a wrapper installed before the page's
// scripts run), and the pace of those frames' own timestamps, which is the
// display's tempo. It is the same N frames the engine's `--frames=N` runs, so
// bench_pages.py can put the two side by side. A static page schedules no
// frame; the steady fields then stay null and nothing is invented.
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

// The steady-state probe, installed before any page script runs: every
// requestAnimationFrame the page asks for is timed from inside, so
// `cost` is the page's own work per frame (the callback body, as
// performance.now sees it) and `pace` is the space between the frames'
// own timestamps, which is the display's tempo, not the page's work.
// Static pages schedule no frame; their arrays stay empty and the caller
// reports no steady numbers rather than inventing them.
function frameProbe(frames) {
  const original = window.requestAnimationFrame.bind(window);
  window.__frameProbe = { requested: frames, cost: [], pace: [], last: null };
  window.requestAnimationFrame = (cb) => original((t) => {
    const state = window.__frameProbe;
    const began = performance.now();
    try {
      cb(t);
    } finally {
      state.cost.push(performance.now() - began);
      if (state.last !== null) state.pace.push(t - state.last);
      state.last = t;
    }
  });
}

async function onePage(browser, url, width, height, shot, frames) {
  const started = process.hrtime.bigint();
  const page = await browser.newPage();
  let steady = null;
  try {
    await page.setViewport({ width, height, deviceScaleFactor: 1 });
    if (frames > 0) await page.evaluateOnNewDocument(frameProbe, frames);
    await page.goto(url, { waitUntil: 'load', timeout: 60000 });
    await page.screenshot({ path: shot, type: 'png' });
    if (frames > 0) {
      // A page that animates reaches the count in well under a second; a
      // static page schedules no frame at all. Either way the answer is
      // what the page did, never a wait invented for it.
      try {
        await page.waitForFunction(
          (n) => window.__frameProbe && window.__frameProbe.cost.length >= n,
          { timeout: 3000, polling: 250 }, frames);
      } catch { /* the frames the page did schedule are the answer */ }
      steady = await page.evaluate(() => {
        const state = window.__frameProbe;
        return state && { requested: state.requested, frames: state.cost.length,
                          cost_ms: state.cost.slice(), pace_ms: state.pace.slice() };
      });
    }
  } finally {
    await page.close();
  }
  return { elapsed_ms: Number(process.hrtime.bigint() - started) / 1e6, steady };
}

async function main() {
  const url = arg('url');
  const runs = Number(arg('runs', '3'));
  const width = Number(arg('width', '800'));
  const height = Number(arg('height', '600'));
  const warm = process.argv.includes('--warm');
  const frames = Number(arg('frames', '0'));
  const shot = path.resolve(arg('shot', 'build/bench-pages/page.png'));
  const out = path.resolve(arg('out', 'build/bench-pages/page.json'));
  if (!url) throw new Error('--url <url> is required');
  if (!Number.isInteger(runs) || runs < 1) throw new Error('--runs must be a positive integer');
  if (!Number.isInteger(frames) || frames < 0) throw new Error('--frames must be a non-negative integer');
  await fs.mkdir(path.dirname(shot), { recursive: true });
  await fs.mkdir(path.dirname(out), { recursive: true });

  const executablePath = await packaged.executablePath();
  const args = packaged.args.filter((value) => value !== '--single-process');
  const times = [];
  const steadies = [];
  const versions = new Set();

  if (warm) {
    const browser = await puppeteer.launch({ executablePath, args, headless: true });
    try {
      versions.add(await browser.version());
      for (let run = 0; run < runs; run++) {
        const one = await onePage(browser, url, width, height, shot, frames);
        times.push(one.elapsed_ms);
        if (one.steady) steadies.push(one.steady);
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
        const one = await onePage(browser, url, width, height, shot, frames);
        if (one.steady) steadies.push(one.steady);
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
  if (frames > 0) {
    // The medians of what the page's own frames cost and of the space
    // between the frames' timestamps. `fps` is the display's tempo, not
    // the page's work; the cost medians are the work. A static page has
    // no frame probe answer at all and the field stays absent.
    const pooledCost = steadies.flatMap((s) => s.cost_ms).sort((a, b) => a - b);
    const pooledPace = steadies.flatMap((s) => s.pace_ms).sort((a, b) => a - b);
    const middle = (sorted) => sorted.length === 0 ? null
      : sorted.length % 2 ? sorted[(sorted.length - 1) / 2]
      : (sorted[sorted.length / 2 - 1] + sorted[sorted.length / 2]) / 2;
    const costMedian = middle(pooledCost);
    const paceMedian = middle(pooledPace);
    result.steady = {
      frames_requested: frames,
      frames_seen: steadies.reduce((sum, s) => sum + s.frames, 0),
      runs: steadies.length,
      cost_median_ms: costMedian === null ? null : Number(costMedian.toFixed(3)),
      pace_median_ms: paceMedian === null ? null : Number(paceMedian.toFixed(3)),
      fps: paceMedian ? Number((1000 / paceMedian).toFixed(1)) : null,
    };
  }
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
