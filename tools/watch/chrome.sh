#!/bin/bash
# A page of a trial, run in the reference browser, so that what a pull
# request answers is held against a browser and not against what the landing
# session thinks the answer is.
#
#   tools/watch/chrome.sh PAGE.html SCRIPT.js   the page set in the browser (800 by 600), the script
#                                               run in it; prints the lines the script gave to OUT
#   tools/watch/chrome.sh --goto URL [URL...]   loads each URL and waits until its requests have
#                                               ended (a trial that counts requests on a server of
#                                               its own, as #896's did)
#   tools/watch/chrome.sh --files SCRIPT.js PAGE.html [PAGE.html...]
#                                               each page loaded from its file, as the bytes it is
#                                               (a file: URL; nothing of it passes through a string),
#                                               the script run in it after its load; prints the
#                                               lines as `NAME | line`, NAME the file's name
#                                               without `.html`. For what is decided before a page
#                                               is text: its encoding, a byte order mark, a `meta`
#                                               the parser meets late (#1024, 10 December 2026:
#                                               the first form sets the page as a string, which
#                                               has no encoding left to decide)
#
# SCRIPT.js begins with the line `function OUT(s) { console.log(s); }`, so the
# same file runs here as `build/litebird --run-script SCRIPT.js PAGE.html`,
# and it declares no `lines` at its top level (the driver has one; status 9
# and the line when it does),
# and the two outputs are compared line for line (tools/watch/compare.py;
# tools/watch/try.sh does all three).
#
# The browser is the one `make reference-diff` uses (Chromium 158, the
# package @sparticuz/chromium), in $WATCH_SANDBOX/build/reference; it is put
# there when it is not (npm, about a minute). The page is run by
# tools/selectors/select_ask.cjs, the driver of the selector lane.
#
# Why: twice on 7 December 2026 the landing session judged by its own
# reading. It wrote that #876 made main worse where #876 was right (a
# container query with an unknown feature selects no container), and it told
# the person that #870 "holds: 42 of 45 queries, none lost", on which the
# person had it carried; against this browser, on 96 queries of the kind a
# page writes, #870 mended 27 and lost 28, and was reverted the next day.
# The browser had been in the sandbox the whole time.
set -u
SB="${WATCH_SANDBOX:-/tmp/sandbox}"
# /tmp/sandbox is the landing session's (tools/watch/setup.sh makes it). An
# agent has none, and on 14 December 2026 the agent of #975 said that it
# had no browser for that reason, and that every browser answer in its
# pull request had been handed to it by a landing session. Without that
# directory the checkout this script stands in serves, and the browser goes
# into its build/reference.
[ -d "$SB" ] || SB="$(cd "$(dirname "$0")/../.." && pwd)"
STATE="${WATCH_STATE:-/tmp/watch}"
REF="$SB/build/reference"
mkdir -p "$STATE"
# One browser at a time. Two calls share $STATE/chrome.cases.json,
# chrome.out.json and chrome.err, and on 12 December 2026, with two started
# side by side, one page's answers were written into the other page's file
# (`arr.chrome` held the lines of `mv`); nothing said so. The second waits.
exec 7> "$STATE/chrome.lock"; flock 7
if [ ! -d "$REF/node_modules/puppeteer-core" ]; then
  ( cd "$SB" && python3 -c "
import sys
sys.path.insert(0, 'tools/selectors'); sys.path.insert(0, 'tools/reference')
import diff_selectors as d
print('chrome.sh: the reference browser is put into build/reference:', d.reference_root('build/reference'), file=sys.stderr)" ) \
    || { echo "chrome.sh: no reference browser in $REF, and it could not be put there"; exit 9; }
fi
export NODE_PATH="$REF/node_modules"
[ -d "$REF/lib/lib" ] && export LD_LIBRARY_PATH="$REF/lib/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
if [ "${1:-}" = "--goto" ]; then
  shift
  [ $# -gt 0 ] || { echo "chrome.sh --goto URL [URL...]"; exit 9; }
  cat > "$STATE/chrome.goto.cjs" <<'JS'
const puppeteer = require('puppeteer-core'); const packaged = require('@sparticuz/chromium').default;
(async () => {
  const browser = await puppeteer.launch({ executablePath: await packaged.executablePath(), args: packaged.args.filter((a) => a !== '--single-process'), headless: true });
  for (const url of process.argv.slice(2)) {
    const page = await browser.newPage();
    try { await page.goto(url, { waitUntil: 'networkidle0', timeout: 15000 }); } catch (e) { console.log('ERROR ' + url + ' ' + e.message); }
    await page.close();
  }
  await browser.close();
})();
JS
  ( cd "$SB" && timeout 280 node "$STATE/chrome.goto.cjs" "$@" )
  exit $?
fi
if [ "${1:-}" = "--files" ]; then
  shift
  [ $# -ge 2 ] && [ -f "$1" ] || { echo "chrome.sh --files SCRIPT.js PAGE.html [PAGE.html...]"; exit 9; }
  script="$(readlink -f "$1")"; shift
  head -1 "$script" | grep -qx 'function OUT(s) { console.log(s); }' || { echo "chrome.sh: $script does not begin with the line \`function OUT(s) { console.log(s); }\`"; exit 9; }
  list="$STATE/chrome.files.txt"; : > "$list"
  for page in "$@"; do
    [ -f "$page" ] || { echo "chrome.sh: no file $page"; exit 9; }
    readlink -f "$page" >> "$list"
  done
  cat > "$STATE/chrome.files.cjs" <<'JS'
// Each page is navigated to as a file: URL, so the browser decides its
// encoding from the bytes, as it does for a page a server sends without a
// charset. One browser, a fresh context for each page; the script is the
// one the engine runs, with OUT collecting instead of printing.
const fs = require('node:fs'); const path = require('node:path'); const { pathToFileURL } = require('node:url');
const puppeteer = require('puppeteer-core'); const packaged = require('@sparticuz/chromium').default;
(async () => {
  const code = fs.readFileSync(process.argv[2], 'utf8').replace(/^function OUT\(s\) \{ console\.log\(s\); \}\n?/, '');
  const body = '(() => { const lines = []; const OUT = (s) => lines.push(String(s));\n' + code + '\n return lines.join("\\n"); })()';
  const pages = fs.readFileSync(process.argv[3], 'utf8').split('\n').filter(Boolean);
  const browser = await puppeteer.launch({ executablePath: await packaged.executablePath(), args: packaged.args.filter((a) => a !== '--single-process').concat(['--allow-file-access-from-files']), headless: true });
  for (const file of pages) {
    const name = path.basename(file).replace(/\.html?$/, '');
    const ctx = await browser.createBrowserContext(); const page = await ctx.newPage();
    try {
      await page.setViewport({ width: 800, height: 600, deviceScaleFactor: 1 });
      await page.goto(pathToFileURL(file).href, { waitUntil: 'load', timeout: 20000 });
      const output = await page.evaluate(body);
      for (const line of output.split('\n')) console.log(name + ' | ' + line);
    } catch (e) { console.log(name + ' | ERROR => ' + String(e && e.message ? e.message : e).split('\n')[0]); }
    await ctx.close();
  }
  await browser.close();
})().catch((e) => { console.error(e && e.stack ? e.stack : String(e)); process.exit(1); });
JS
  ( cd "$SB" && timeout "${CHROME_SECONDS:-280}" node "$STATE/chrome.files.cjs" "$script" "$list" 2> "$STATE/chrome.err" )
  rc=$?
  [ $rc -eq 0 ] || echo "chrome.sh: the browser ended with status $rc: $(tail -2 "$STATE/chrome.err" | tr '\n' ' ')"
  exit $rc
fi
[ $# -eq 2 ] && [ -f "$1" ] && [ -f "$2" ] || { echo "chrome.sh PAGE.html SCRIPT.js   |   chrome.sh --goto URL [URL...]   |   chrome.sh --files SCRIPT.js PAGE.html..."; exit 9; }
python3 - "$1" "$2" > "$STATE/chrome.cases.json" <<'PY' || exit 9
import json, re, sys
code = open(sys.argv[2]).read()
if not code.startswith('function OUT(s) { console.log(s); }\n'):
    sys.exit('chrome.sh: %s does not begin with the line `function OUT(s) { console.log(s); }`' % sys.argv[2])
# The driver (tools/selectors/select_ask.cjs) runs the script inside
# `(() => { const lines = []; const OUT = ...; SCRIPT; return lines.join(...) })()`,
# so a script that declares a `lines` of its own at its top level does not
# run in the browser at all ("Identifier 'lines' has already been declared",
# 8 December 2026), while the engine runs it. Said here, before the browser
# is started, with the line.
# What stands inside a string is no declaration: on 12 December 2026 the line
# `var N = ["...", "max-height 10px, three lines, no box", ...]` was refused
# for the word in its second string, and the page was renamed to get on.
def bare(line):
    return re.sub(r'"(?:[^"\\]|\\.)*"|\'(?:[^\'\\]|\\.)*\'', '""', line)
for number, line in enumerate(code.split('\n'), 1):
    line = bare(line)
    if re.match(r'(var|let|const)\b[^;]*?(^|[\s,])lines\s*(=|,|;|$)', line) or re.match(r'function\s+lines\b', line):
        sys.exit('chrome.sh: %s, line %d, declares `lines` at its top level, and the driver keeps what OUT is given in a constant of that name: call yours something else' % (sys.argv[2], number))
print(json.dumps({"cases": [{"name": "page", "html": open(sys.argv[1]).read(), "code": code}]}))
PY
rm -f "$STATE/chrome.out.json"
( cd "$SB" && timeout 150 node tools/selectors/select_ask.cjs --cases "$STATE/chrome.cases.json" --out "$STATE/chrome.out.json" 2> "$STATE/chrome.err" )
[ -s "$STATE/chrome.out.json" ] || { echo "chrome.sh: the browser gave nothing: $(tail -2 "$STATE/chrome.err" | tr '\n' ' ')"; exit 1; }
python3 - "$STATE/chrome.out.json" <<'PY'
import json, sys
page = json.load(open(sys.argv[1]))['answers']['page']
if 'output' in page:
    print(page['output'])
else:
    print('ERROR ' + page.get('error', ''))
    sys.exit(1)
PY
