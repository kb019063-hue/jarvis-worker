# A legacy `GMT` offset takes more digits than the browser does

**What was wrong:** `parse_legacy` flattened every digit after `GMT`/`UTC` into
an `HHMM` value and ignored where colons occurred; a long unseparated offset
therefore became a valid timestamp. It also did not recognize `UT` as an
explicit UTC designator. Chromium 158, with `Wed, 09 Aug 1995 00:00:00` before
the offset, gave these answers:

| offset | Chromium 158 | engine before Phase 1232 |
| --- | --- | --- |
| `GMT+0100` | `807922800000` | the same |
| `GMT+9999` | `807564060000` | the same |
| `GMT+999` | `807888060000` | the same |
| `GMT+12345` | `NaN` | `807480900000` |
| `UTC+01000` | `NaN` | `807890400000` |
| `GMT+999999` | `NaN` | `807564060000` |
| `GMT+01:00:00` | `NaN` | `807566400000` |

**What changed:** An unseparated offset now has at most four digits, including
leading zeroes. A colon separates the hour field from an optional minute field
instead of being discarded: Chromium accepts the unusual `GMT+0100:00` as a
100-hour offset, treats `GMT+01:000` as one hour, accepts `GMT+01:` and
`GMT+01::00` as one hour, and rejects `GMT+01:00:` and `GMT+01:00:00`. The
parser preserves those measured cases for `GMT`, `UTC` and `UT`. Phase 584's
large unseparated-offset expectations were updated to reflect the narrower
browser grammar; its minute and second overflow checks remain.

**How it was verified:**

- `WATCH_STATE=/tmp/watch TRY_LOT=build/litebird bash tools/watch/try.sh tests/canvas/1232-legacy-gmt-offset-grammar` — **115 lines**, main differed on **61**, Phase 1232 differed on **0**: **61 mended, 0 lost**.
- `TZ=UTC make -j2 test` — **1,109/1,109** engine suites and **114/114** cross-origin checks.
- `python3 tools/conformance/verify_date_legacy_overflow.py --binary build/litebird` — **78/78** engine-policy answers; Node agrees with **8/8** ordinary controls.
- `TZ=UTC python3 tools/conformance/run_test262.py --jobs 2 --binary before=/tmp/watch/pm/litebird --binary after=build/litebird built-ins language annexB` — **39,185/47,967** passing before and after, **0 gained, 0 lost**.

**Still open:** Nothing in the measured GMT/UTC/UT numeric-offset cases. Other
implementation-defined legacy date spellings are outside this task.

## Files

`src/js/BuiltinsDate.cpp`, `tests/suites/1232-legacy-gmt-offset-grammar.cpp`,
`tests/suites/584-date-legacy-overflow.cpp`,
`tests/canvas/1232-legacy-gmt-offset-grammar.html`,
`tests/canvas/1232-legacy-gmt-offset-grammar.js`,
`tools/conformance/verify_date_legacy_overflow.py`

## Described in

Phase 584's bound (`docs/tasks/legacy-date-time-fields-are-bounded-since-phase-584.md`)
prevented integer overflow but did not constrain the legacy offset grammar.

## Note

Measured against the repository's Chromium 158 reference browser with
`tools/watch/try.sh`; the 115-line trial includes all three UTC designators,
signed forms, long offsets, and the colon spellings above.
