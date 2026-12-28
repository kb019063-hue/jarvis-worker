#!/usr/bin/env node
// Compare the finite MessageChannel chain with Chromium, then verify that the
// engine still cuts an endless ready-task stream at its configured ceiling.
// Run with NODE_PATH=build/reference/node_modules node tests/dom/1261-measure-message-channel-settlement.cjs [LITEBIRD]
'use strict';

const assert = require('node:assert/strict');
const {spawnSync} = require('node:child_process');
const path = require('node:path');
const {pathToFileURL} = require('node:url');
const {performance} = require('node:perf_hooks');
const puppeteer = require('puppeteer-core');
const chromium = require('@sparticuz/chromium').default;

const root = path.resolve(__dirname, '../..');
const finiteHtml = path.join(__dirname, '1261-message-channel.html');
const finiteJs = path.join(__dirname, '1261-message-channel.js');
const endlessHtml = path.join(__dirname, '1261-message-channel-endless.html');
const endlessJs = path.join(__dirname, '1261-message-channel-endless.js');
const binary = path.resolve(process.argv[2] || path.join(root, 'build/litebird'));
const expected = 'finite channel => done 800001';

function run(binaryPath, scriptPath, htmlPath) {
  const started = performance.now();
  const result = spawnSync(binaryPath, ['--wall-limit=10', '--run-script', scriptPath, htmlPath], {
    cwd: root,
    encoding: 'utf8',
    timeout: 25000,
    maxBuffer: 4 * 1024 * 1024,
  });
  if (result.error) throw result.error;
  return {...result, elapsedMs: performance.now() - started};
}

async function main() {
  const browser = await puppeteer.launch({
    executablePath: await chromium.executablePath(),
    args: chromium.args.filter((arg) => arg !== '--single-process'),
    headless: true,
  });
  let browserAnswer;
  let browserVersion;
  try {
    const page = await browser.newPage();
    const messages = [];
    page.on('console', (message) => messages.push(message.text()));
    await page.goto(pathToFileURL(finiteHtml).href, {waitUntil: 'load', timeout: 20000});
    await page.addScriptTag({path: finiteJs});
    await page.waitForFunction(
      () => document.documentElement.getAttribute('data-finished') === '800001',
      {timeout: 30000},
    );
    browserAnswer = messages.find((line) => line.startsWith('finite channel => '));
    browserVersion = await browser.version();
  } finally {
    await browser.close();
  }
  assert.equal(browserAnswer, expected, `unexpected browser result: ${browserAnswer}`);
  console.log(`${browserVersion}: ${browserAnswer}`);

  const finite = run(binary, finiteJs, finiteHtml);
  assert.equal(finite.status, 0, `engine exit ${finite.status}: ${finite.stderr}`);
  const engineAnswer = finite.stdout.split(/\r?\n/).find((line) => line.startsWith('finite channel => '));
  assert.equal(engineAnswer, browserAnswer, `engine stdout:\n${finite.stdout}\nstderr:\n${finite.stderr}`);
  console.log(`${binary}: ${engineAnswer}; ${(finite.elapsedMs / 1000).toFixed(3)} s`);

  const endless = run(binary, endlessJs, endlessHtml);
  assert.equal(endless.status, 0, `endless control exit ${endless.status}: ${endless.stderr}`);
  assert.match(endless.stderr, /after 1000000 callbacks with more still due \(the count a page is given\)/);
  assert.ok(endless.elapsedMs < 10000, `endless control exceeded the 10-second bound: ${endless.elapsedMs} ms`);
  console.log(`endless control: count cutoff at 1,000,000 in ${(endless.elapsedMs / 1000).toFixed(3)} s`);
}

main().catch((error) => {
  console.error(error && error.stack ? error.stack : String(error));
  process.exitCode = 1;
});
