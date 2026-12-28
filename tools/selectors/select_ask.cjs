// Asks the reference engine the selector questions, over the same cases.
//
//     node tools/selectors/select_ask.cjs --cases /tmp/cases.json \
//          --out /tmp/chromium.json
//
// Reads `{cases: [{name, html, code}]}`, and writes
// `{reference, version, answers: {name: {output} | {error}}}`: the same text
// `jsdom_run.mjs` is handed, run the way a deferred script runs. OUT(s) is
// collected into an array here rather than printed, because a page evaluated
// over the debugging protocol hands back a value and does not share our stdout
// — which is the only way in which the two references are run differently, and
// the reason the program's *text* is written once, in gen_cases.py.
//
// One browser, one fresh page per case: launching a Chromium per case would
// make the reference the slowest thing in the oracle, which is not a
// measurement of anything about the selector engine.
//
// The page is set with setContent, not by navigating at a file: URL, so the
// reference reads exactly the bytes the case holds. Nothing is loaded from the
// network and no stylesheet is fetched — the cases have no `link` and no `img`,
// which is what `--count` of `gen_cases.py` guarantees and what makes a case
// reproducible in a sandbox with no network.

const fs = require('node:fs/promises');
const path = require('node:path');
const puppeteer = require('puppeteer-core');
const packaged = require('@sparticuz/chromium').default;

function arg(name, dflt) {
  const i = process.argv.indexOf('--' + name);
  return i >= 0 && process.argv[i + 1] ? process.argv[i + 1] : dflt;
}

async function main() {
  const casesPath = path.resolve(arg('cases', ''));
  const out = path.resolve(arg('out', 'build/selectors/chromium.json'));
  if (!casesPath) throw new Error('--cases <file> is required');
  const cases = JSON.parse(await fs.readFile(casesPath, 'utf8')).cases;
  if (!Array.isArray(cases) || !cases.length) throw new Error(`${casesPath} holds no cases`);

  const browser = await puppeteer.launch({
    executablePath: await packaged.executablePath(),
    args: packaged.args.filter((a) => a !== '--single-process'),
    headless: true,
  });
  const result = {reference: 'chromium', version: 'unknown', answers: {}};
  try {
    result.version = (await browser.version()).replace(/^HeadlessChrome\//, '');
    for (const item of cases) {
      const ctx = await browser.createBrowserContext();
      const page = await ctx.newPage();
      try {
        await page.setViewport({width: 800, height: 600, deviceScaleFactor: 1});
        await page.setContent(item.html, {waitUntil: 'load', timeout: 20000});
        // The case's program starts with `function OUT(s) { console.log(s); }`,
        // which is how it stays runnable by hand in a browser. Here OUT collects
        // instead of printing, so the shim is taken out and the collector is
        // named the same: one program, and the only difference between the two
        // references is how a line leaves the page.
        const stripped = item.code.replace(/^function OUT\(s\) \{ console\.log\(s\); \}\n?/, '');
        const body = '(() => { const lines = []; const OUT = (s) => lines.push(String(s));\n'
          + stripped + '\n return lines.join("\\n"); })()';
        const output = await page.evaluate(body);
        result.answers[item.name] = {output};
      } catch (error) {
        // A case the reference cannot answer is refused, not counted as a
        // difference: the harness excludes it and says so, because an
        // unanswerable case that reads as a defect is how an oracle loses the
        // right to be believed about the answerable ones.
        result.answers[item.name] = {error: String(error && error.message ? error.message : error)};
      } finally {
        await ctx.close();
      }
    }
  } finally {
    await browser.close();
  }
  await fs.mkdir(path.dirname(out), {recursive: true});
  await fs.writeFile(out, JSON.stringify(result) + '\n');
  process.stderr.write(`  chromium ${result.version}: ${Object.keys(result.answers).length} cases -> ${out}\n`);
}

main().catch((error) => { console.error(error && error.stack ? error.stack : String(error)); process.exit(1); });
