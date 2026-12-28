# Phase 576: The legacy Date year setter exists

## What was wrong

Litebird exposed `Date.prototype.getYear` and the modern full-year setters
but not the corresponding legacy Annex B `setYear` method. This is not an
alias for `setFullYear`: it maps truncated years 0 through 99 to 1900
through 1999 and recovers an invalid Date using calendar +0 as a local
January 1 midnight, not LocalTime(+0).

## What changed

Install a branded, non-constructible, length-one `setYear` method in
`src/js/BuiltinsDate.cpp`, with the normal writable, non-enumerable,
configurable prototype property. It snapshots the internal DateValue and
localizes that snapshot before converting the year argument. It applies
the legacy MakeFullYear mapping, preserves the snapshot's month, date and
time, converts the resulting wall time back to UTC and applies TimeClip.
Conversion errors leave the Date as the conversion hook left it; a normal
NaN result instead writes NaN. Extra arguments are ignored.

The existing calendar/timezone helpers are reused, but the unrelated
parser and existing setter implementations are not changed. `setFullYear`
remains the preferred modern method and does not gain the legacy mapping.

## Verification

The standalone suite `tests/suites/576-date-set-year.cpp` has **171 checks**.
It exercises descriptors, method metadata/non-construction, branding before
conversion, five starting Dates and 26 numeric year inputs, primitive and
object conversion, omitted/extra arguments, mutation and exceptions during
conversion, invalid-Date recovery, poisoned getters and collection during
conversion. The numeric cases include fractional and signed-zero boundaries,
0/99/100, leap-day normalization, expanded years, infinities and clipping.
The reference uses existing `setFullYear` only for calendar/timezone
arithmetic; legacy mapping, recovery, conversion and snapshot behavior are
asserted separately.

References:

- ECMA-262 at [`7cff4afe1dd8ee44d877de8dd7e6853f71cf1fd1`](https://github.com/tc39/ecma262/blob/7cff4afe1dd8ee44d877de8dd7e6853f71cf1fd1/spec.html), Annex B Date.prototype.setYear and MakeFullYear. Its algorithm reads and localizes DateValue before ToNumber.
- test262 pinned at `2e58f87d8350ad51224617a041c6e041d52f8444`, `annexB/built-ins/Date/prototype/setYear`, including the two 2024 DateValue-before-ToNumber cases.

### Node is not the snapshot oracle

Node v22.22.3 with `--expose-gc` matches **168/171** checks in UTC,
America/New_York and Asia/Kolkata. The three differences are named
`snapshot before mutation during conversion 0`, `snapshot before mutation
during conversion 1`, and `valid snapshot survives conversion invalidation`.
Node does not preserve the snapshot's calendar fields in these cases;
its results follow the hook's mutated calendar (or zeroed fields after
invalidation). These assertions are retained, not changed to Node's answer.
The independent Node evidence validates the remaining numeric/descriptor/
conversion behavior, not the three specified snapshots. Both pinned 2024
test262 snapshot tests pass in Node: their chosen values do not expose
these month/day/time differences.

For example, in UTC this prints January 1, 1999 on Node instead of the
specified July 15, 1999 with the original time of day:

```js
var d = new Date(2000, 6, 15, 12, 34, 56, 789);
d.setYear({ valueOf: function () { d.setTime(NaN); return 99; } });
console.log(d.toISOString());
```

### Reproduce the focused comparison

Build base `186fd2d7cfe6da1d0e5e4469490c6e06eb42c184` before applying the
patch and save it as `build/litebird-before-576`. After applying the patch:

```sh
make -j2 build/litebird
python3 - <<'PY'
from pathlib import Path
s = Path('tests/suites/576-date-set-year.cpp').read_text()
js = s.split('R"JS(', 1)[1].split(')JS"', 1)[0]
Path('build/576-probe.js').write_text('console.log(' + js.strip().rstrip(';') + ');\n')
PY
for zone in UTC America/New_York Asia/Kolkata; do
  TZ="$zone" build/litebird --run-js "$(cat build/576-probe.js)"
  TZ="$zone" node --expose-gc build/576-probe.js
done
python3 tools/conformance/run_test262.py built-ins/Date annexB/built-ins/Date \
  --binary before=build/litebird-before-576 --binary now=build/litebird \
  --json build/576-date-comparison.json
```

The fixed plain engine returns **`ok 171` in all three zones**. The exact
same probe fails **160 checks per zone** on the saved base engine. Node
prints only the three snapshot differences described above.

Combined ordinary and Annex B Date test262 improves **608 → 622 / 634**,
**14 gained and zero lost**. All gains are in the setYear directory, which
improves **0 → 14/14**. Annex B Date improves **10 → 24/24** and ordinary
Date stays **598/610**. These are focused Date measurements, not an overall
engine score.

### Canonical sanitizer engine

```sh
make -j2 asan-build
for zone in UTC America/New_York Asia/Kolkata; do
  TZ="$zone" ASAN_OPTIONS=detect_leaks=0 build-asan/litebird \
    --run-js "$(cat build/576-probe.js)"
done
ASAN_OPTIONS=detect_leaks=0 python3 tools/conformance/run_test262.py \
  built-ins/Date annexB/built-ins/Date --binary asan=build-asan/litebird \
  --min-pass 622 --json build/576-asan-date.json
```

The full engine uses the canonical **-O1 -g ASan/UBSan** flags and prints
**`ok 171` in all three zones**. It passes **622/634** combined Date cases,
with exactly the same per-test statuses as the fixed plain engine. The
complete result JSON contains no sanitizer diagnostics. Leak detection is
disabled as in the repository's sanitizer targets.

### Broader plain-build checks

| Command | Result |
| --- | --- |
| `make test` | **605/605** engine suites and **114/114** cross-origin checks |
| `make conformance` | **1,973/1,973** |
| `make js-conformance` (unloaded rerun) | **1,154/1,158**, everyday **90/90**, zero crashes/timeouts |
| `make dom-conformance` | **678/678** |
| `make url-conformance` | **1,188/1,188** |
| `make xml-conformance` | **1,718/1,718** applicable cases |
| `make wpt` | **9,570/9,824**, only the 254 listed failures |
| `make diff-trees` | **6,000/6,000** match corrected parse5 |
| `make diff-xml` | **4,000** documents, zero discrepancies where both references agree; **3,000/3,000** round trips |
| `make render-conformance` | **67/68** original pages (recorded AVIF decoder gap), **41/41** body-origin pages, **45,016/45,016** canvas checks |
| `make fuzz` | **400** parser mutations, **400** pipeline runs, **600** XML mutations and **1,927** original documents, **2,400** media mutations, **5,009** color inputs, Brotli **53 valid / 49 bomb-cap / 6 invalid / 2,000 mutations**; all clean |

Full `make fuzz` exits successfully with zero findings. Documentation,
suite-shape, metrics and whitespace checks pass.

`diff-xml` uses lxml installed only under ignored `build/576-python-deps`
and added to PYTHONPATH. The first JavaScript corpus run overlapped the
cold sanitizer and unit builds and scored 1,152/1,158 with two timeouts.
After those finished, a rerun with no competing process restored
1,154/1,158 and zero timeouts; its floor was not lowered. No existing
corpus expectation, metrics ledger, shared suite count or CI floor changed.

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

Other Date parsing/ISO validation, timezone algorithms, locales, realms and
unrelated method metadata remain separate. This closes the missing legacy
setter, not all Date conformance; it does not change the shared calendar
or daylight-saving disambiguation algorithm.
