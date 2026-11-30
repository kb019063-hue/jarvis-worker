# Phase 594 — Date month normalization avoids an unsafe cast

Finding 594. `make_time` computed the month remainder by subtracting
`floor(month / 12) * 12` and converted it to `int` **before** checking the
normalized year. For `Date.UTC(2000, Number.MAX_VALUE, 1)` the product
becomes infinity and conversion of the resulting infinity to `int` is
undefined behavior. At smaller but still enormous exact months, subtraction
can instead lose the remainder: the exact month `2^56` is four modulo twelve,
but subtraction produced zero.

The existing normalized-year limit is checked first; the month remainder is
computed with `fmod` and normalized to 0–11 before the integer cast. Ordinary
months and the existing year limit retain their behavior. This removes the
unsafe conversion and fixes the sampled cancelling-month cases without a
claim that all very large component combinations are now correct.

## Verification

- `python3 tools/conformance/verify_date_month_overflow.py --binary build/litebird-before-594`:
  **38/50** checks agree with independently calculated integer calendar
  arithmetic; after the change **50/50**. Both Date.UTC and setUTCFullYear
  are exercised. Node agrees with **28/28** ordinary and non-cancelling
  controls; it returns NaN for the extreme cancelling examples, so the latter
  are not counted as Node conformance. For those, the independently computed
  year quotient and modulo normalize to year zero before MakeDay's finite
  time-value check (ECMA-262 `MakeDay` at revision `7cff4af`).
- A targeted `-fsanitize=undefined,float-cast-overflow` build of only
  `BuiltinsDate.cpp`, linked with the normal remaining objects, reports the
  baseline cast of ±infinity to `int` for ±Number.MAX_VALUE months. The fixed
  file returns NaN for both and passes the **50/50** oracle without sanitizer
  reports. This is not a full sanitized build of the engine.
- `make -j2 test`: **623/623** engine suites and **114/114** cross-origin
  checks passed, including `tests/suites/594-date-month-overflow.cpp`.
- `TZ=UTC python3 tools/conformance/run_test262.py --jobs 2 --binary before=build/litebird-before-594 --binary after=build/litebird built-ins/Date`:
  pinned test262 **599/610 → 599/610**, no gains or losses.
- Existing Date offset, end-of-day and legacy-overflow oracles remain
  **784/784**, **1,728/1,728** and **78/78**, respectively.
- `make js-conformance`: **1,153/1,158**, unchanged from the baseline;
  everyday probes **90/90**. `check_suites.py` and `check_docs.py` pass.

Remaining: for very large negative months, binary64 division can round before
`floor`, producing a wrong balanced year in some cancelling cases; the oracle
explicitly excludes those inputs. The existing ±400,000 year guard is not the
exact finite-time-value boundary required by MakeDay. Those limitations,
other date arithmetic and timezone paths are not fixed here.
