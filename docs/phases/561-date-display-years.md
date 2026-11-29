# Phase 561: Date display years are not ISO expanded years

## What was wrong

Date's display methods used two incompatible shortcuts. `toUTCString`
(and the `toGMTString` entry point) reused the ISO year formatter, emitting
`-000001` for year -1 and `+010000` for year 10000. Local `toDateString`
and `toString` used unpadded ordinary number text for negative years,
emitting `-1` instead of `-0001`.

ECMA-262's DateString and Date.prototype.toUTCString algorithms require
a minus sign only for a negative year, followed by the absolute year
padded to **at least four digits**. `toISOString` instead has the separate
four-digit/signed-six-digit expanded-year rule. These formats must not
share a year formatter.

## What changed

`src/js/BuiltinsDate.cpp` gains a display-year helper implementing the
minimum-four-digit rule. The local date part and UTC display use it; the
ISO formatter remains unchanged and is still used by `toISOString`.
There is no calendar, timezone, parser, metadata or receiver-branding
change. The scope is the formatting gap explicitly left by Phase 551.

## Verification

The standalone suite is `tests/suites/561-date-display-years.cpp`.
It has **236 checks**: 26 years spanning one to six digits on each side
of zero, seven boundary/time cases (both TimeClip ends and transitions
around years zero and 10000), UTC/GMT/local/combined display, ISO exact
output and ISO round trips, invalid Dates, invalid receivers, poisoned
own getters and collection before formatting.

The same script returns **`ok 236`** in Node v22.22.3 with `--expose-gc`
in UTC, America/New_York and Asia/Kolkata. Expected year spellings are
constructed from the standard's two separate padding rules; other date
fields are read using calendar getters, because calendar calculation is
not what this suite changes. Local time-zone suffixes are not compared
across engines: the combined local string is checked against the expected
date plus that engine's unchanged `toTimeString()`.

Reference: ECMA-262 at
[`7cff4afe1dd8ee44d877de8dd7e6853f71cf1fd1`](https://github.com/tc39/ecma262/blob/7cff4afe1dd8ee44d877de8dd7e6853f71cf1fd1/spec.html),
DateString and Date.prototype.toUTCString; test262 pinned at
`2e58f87d8350ad51224617a041c6e041d52f8444`, including the three
`negative-year.js` cases for toUTCString, toDateString and toString.

### Reproduce the focused comparison

Build the base `344c998b2f9f56f4ff677cc7e3c91bc7f6d2d0d0` binary before
applying the formatter change and save it as `build/litebird-before-561`.
After applying the change:

```sh
make -j2 build/litebird
python3 - <<'PY'
from pathlib import Path
s = Path('tests/suites/561-date-display-years.cpp').read_text()
js = s.split('R"JS(', 1)[1].split(')JS"', 1)[0]
Path('build/561-probe.js').write_text('console.log(' + js.strip().rstrip(';') + ');\n')
PY
for zone in UTC America/New_York Asia/Kolkata; do
  TZ="$zone" build/litebird --run-js "$(cat build/561-probe.js)"
  TZ="$zone" node --expose-gc build/561-probe.js
done
python3 tools/conformance/run_test262.py built-ins/Date \
  --binary before=build/litebird-before-561 --binary now=build/litebird \
  --json build/561-date-comparison.json
```

The fixed engine and Node each return **`ok 236` in all three zones**.
The exact same probe fails **57 checks in UTC, 59 in New York and 55 in
Kolkata** on the saved base engine, discriminating the display-format
change rather than only retesting already-working behavior.

Pinned Date test262 improves **595 → 598 / 610**, **three gained and zero
lost**, on the same base:

- `built-ins/Date/prototype/toDateString/negative-year.js`
- `built-ins/Date/prototype/toString/negative-year.js`
- `built-ins/Date/prototype/toUTCString/negative-year.js`

This is a focused Date comparison, not an overall engine score. Remaining
failures include signed-zero timezone handling, realm harness support and
method metadata; they are not waived by this formatting fix.

### Broader plain-build checks

| Command | Result |
| --- | --- |
| `make test` | **595/595** engine suites and **114/114** cross-origin checks |
| `make conformance` | **1,973/1,973** |
| `make js-conformance` | **1,154/1,158**, everyday **90/90**, no crashes/timeouts |
| `make dom-conformance` | **678/678** |
| `make url-conformance` | **1,188/1,188** |
| `make xml-conformance` | **1,718/1,718** applicable cases |
| `make wpt` | **9,570/9,824**, only the 254 listed failures |
| `make diff-trees` | **6,000/6,000** match corrected parse5 |
| `make diff-xml` | **4,000** documents, zero discrepancies where both references agree; **3,000/3,000** round trips |
| `make render-conformance` | exits successfully; detailed counts in its log |

`diff-xml` uses lxml installed only under ignored `build/561-python-deps`
and added to PYTHONPATH. The sanitizer engine build and its dependent fuzz
gates are still being completed. No existing corpus expectation, metrics
ledger, shared suite count or CI floor changed.

## What is still open

Parsing the legacy display formats, timezone algorithms, locale support,
realms and Date method metadata/alias identity remain separate. ISO
expanded-year output is intentionally preserved; this does not broaden
Date's parser or claim all Date conformance.
