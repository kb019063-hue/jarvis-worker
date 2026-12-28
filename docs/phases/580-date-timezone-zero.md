# Phase 580: A zero timezone offset is positive zero

## What was wrong

`Date.prototype.getTimezoneOffset` negated the local offset directly.
For a zero offset this emitted `-0`. The specified operation is instead
`(t - LocalTime(t)) / MillisecondsPerMinute`; subtracting identical finite
timestamps produces `+0`. The distinction is observable with `Object.is`
and reciprocals, even though ordinary equality treats the zeros alike.

This also made test262's offsetless-date parsing test fail in UTC: it
uses `new Date(0).getTimezoneOffset()` to form an expected timestamp.
The parser returned the correct `+0`, while the getter made that expected
value `-0`. This is a getter fix, not a parser change.

## What changed

Use the standard's subtraction and division in the getter, reusing the
existing `to_local` helper. Keep the invalid-Date NaN branch and internal
slot branding unchanged. No timezone database, offset lookup, parser,
formatting or daylight-saving disambiguation algorithm changes.

## Verification

`tests/suites/580-date-timezone-zero.cpp` has **77 checks**: metadata,
descriptors/non-construction, receiver branding, 19 timestamp cases each
checked for exact numeric/sign agreement, positive reciprocal when zero,
and wall-clock reconstruction, plus invalid Dates, ignored arguments,
poisoned getters and collection. The cases include negative/positive
instants around the epoch, winter/summer, and both sides of the modern
New York and London DST transitions.

The expected offset is calculated from the timestamp minus a local wall
clock reconstructed with calendar getters and Date.UTC. It never calls
the offset getter under test. All sampled years are above Date.UTC's
legacy 0–99 mapping. The exact script passes **77/77** in Node v22.22.3
with `--expose-gc` in UTC, Europe/London, America/New_York and Asia/Kolkata.
UTC tests zero offsets throughout, London covers zero and nonzero offsets,
New York covers westward/DST offsets and Kolkata covers an eastward offset.

References:

- ECMA-262 at [`7cff4afe1dd8ee44d877de8dd7e6853f71cf1fd1`](https://github.com/tc39/ecma262/blob/7cff4afe1dd8ee44d877de8dd7e6853f71cf1fd1/spec.html), Date.prototype.getTimezoneOffset: return `(tv - LocalTime(tv)) / MillisecondsPerMinute`.
- test262 pinned at `2e58f87d8350ad51224617a041c6e041d52f8444`, including `built-ins/Date/parse/without-utc-offset.js`.

### Reproduce the focused comparison

Build base `8ccd2e498a7f0e620aaad3c4f852d1c6111192f6` before applying the
patch and save it as `build/litebird-before-580`. After applying the patch:

```sh
make -j2 build/litebird
python3 - <<'PY'
from pathlib import Path
s = Path('tests/suites/580-date-timezone-zero.cpp').read_text()
js = s.split('R"JS(', 1)[1].split(')JS"', 1)[0]
Path('build/580-probe.js').write_text('console.log(' + js.strip().rstrip(';') + ');\n')
PY
for zone in UTC Europe/London America/New_York Asia/Kolkata; do
  TZ="$zone" build/litebird --run-js "$(cat build/580-probe.js)"
  TZ="$zone" node --expose-gc build/580-probe.js
done
TZ=UTC python3 tools/conformance/run_test262.py built-ins/Date annexB/built-ins/Date \
  --binary before=build/litebird-before-580 --binary now=build/litebird \
  --json build/580-date-comparison.json
```

The fixed plain engine and Node each print **`ok 77` in all four zones**.
The exact same probe fails **41 checks in UTC** and **16 in London** on
the saved base engine. It already passes **77/77 in New York and Kolkata**,
which have no zero offsets in this sample: those runs check preservation
of the existing nonzero behavior, not additional fixed cases.

Combined Date and Annex B Date test262 improves **622 → 623 / 634** in
UTC, **one gained and zero lost**. The gain is
`built-ins/Date/parse/without-utc-offset.js`; its expected-value getter is
now correct, without changing parsing. Ordinary Date improves
**598 → 599/610**, the parse directory **7 → 8/8**, and Annex B Date stays
**24/24**. These are focused, timezone-qualified Date results, not an
overall engine score. Repeating the same before/after comparison with
`TZ=Europe/London`, `TZ=America/New_York` and `TZ=Asia/Kolkata` leaves their
scores unchanged at **620/634**, **623/634** and **623/634** respectively,
with **zero gains and zero losses in each**. Existing timezone-sensitive
failures are not fixed or waived by this signed-zero change.

### Canonical sanitizer engine

```sh
make -j2 asan-build
for zone in UTC Europe/London America/New_York Asia/Kolkata; do
  TZ="$zone" ASAN_OPTIONS=detect_leaks=0 build-asan/litebird \
    --run-js "$(cat build/580-probe.js)"
done
TZ=UTC ASAN_OPTIONS=detect_leaks=0 python3 tools/conformance/run_test262.py \
  built-ins/Date annexB/built-ins/Date --binary asan=build-asan/litebird \
  --min-pass 623 --json build/580-asan-date.json
```

The full engine uses the canonical **-O1 -g ASan/UBSan** flags and prints
**`ok 77` in all four zones**. It passes **623/634** combined Date cases
in UTC, with exactly the same per-test statuses as the fixed plain engine.
The complete result JSON contains no sanitizer diagnostics. Leak detection
is disabled as in the repository's sanitizer targets.

### Broader plain-build checks

| Command | Result |
| --- | --- |
| `make test` | **612/612** engine suites and **114/114** cross-origin checks |
| `make conformance` | **1,973/1,973** |
| `make js-conformance` (initial run and unloaded rerun) | **1,154/1,158**, everyday **90/90**, zero crashes/timeouts |
| `make dom-conformance` | **678/678** |
| `make url-conformance` | **1,188/1,188** |
| `make xml-conformance` | **1,718/1,718** applicable cases |
| `make wpt` | **9,570/9,824**, only the 254 listed failures |
| `make diff-trees` | **6,000/6,000** match corrected parse5 |
| `make diff-xml` | **4,000** documents, zero discrepancies where both references agree; **3,000/3,000** round trips |
| `make render-conformance` | **68/69** original pages (recorded AVIF decoder gap), **41/41** body-origin pages, **45,016/45,016** canvas checks |
| `make fuzz` | **400** parser mutations, **400** pipeline runs, **600** XML mutations and **1,927** original documents, **2,400** media mutations, **5,009** color inputs, Brotli **53 valid / 49 bomb-cap / 6 invalid / 2,000 mutations**; all clean |

Full `make fuzz` exits successfully with zero findings. Documentation,
suite-shape, metrics and whitespace checks pass.

`diff-xml` uses lxml installed only under ignored `build/580-python-deps`
and added to PYTHONPATH. No existing corpus expectation, metrics ledger,
shared suite count or CI floor changed.

### Local validation limits

The full local `make deep` and `make asan` aggregates were not run. The
monolithic sanitizer units that exhausted the 4 GB sandbox in Phase 538
are not retried here; that phase records the failure/recovery evidence.
Focused canonical-engine sanitizer results are not a passing full
sanitizer-unit gate. Complete default full CI, including all sanitizer
and deep-page jobs, must pass in the landing watch (or on this PR if no
watch is active) before merge. The sanitizer build is paused during the
plain suite run to avoid overlapping its high-memory cases.

## What is still open

General timezone/DST algorithms, historical sub-minute offsets, locales,
realms, other Date parsing/ISO validation and unrelated metadata remain
separate. This does not claim all Date or timezone conformance. No new
task row is added for the closed signed-zero defect; the existing Date
follow-up row retains the broader open work.
