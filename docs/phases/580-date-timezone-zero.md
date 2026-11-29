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
overall engine score. Sanitizer and broader-gate evidence follows its runs.

## What is still open

General timezone/DST algorithms, historical sub-minute offsets, locales,
realms, other Date parsing/ISO validation and unrelated metadata remain
separate. This does not claim all Date or timezone conformance. No new
task row is added for the closed signed-zero defect; the existing Date
follow-up row retains the broader open work.
