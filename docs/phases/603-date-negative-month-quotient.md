# Phase 603 — Date month quotient is floored exactly within int64

Finding 603. Phase 594 fixed the unsafe remainder cast but left the balanced
year computed as `year + floor(month / 12)` in binary64. For sufficiently
large negative months, division rounds a non-integer quotient up to the next
integer before `floor` is applied. For example, the exact floor of
`-(2^56) / 12` is `-6004799503160662`, while binary64 division gives
`-6004799503160661`. When the supplied year cancels the exact quotient, the
old code balanced to year one instead of year zero.

ECMA-262 MakeDay defines the quotient as the mathematical floor, then
converts that integer to a Number. For months in the signed 64-bit range,
`make_time` now computes integer floor division exactly and converts the
quotient to binary64, matching the specification's order. Larger finite
months retain the previous floating path, so this is not a complete arbitrary
precision rewrite. The existing year cutoff is also unchanged.

## Verification

- `python3 tools/conformance/verify_date_month_quotient.py --binary build/litebird-before-603`:
  **214/222** checks agree with exact integer arithmetic; after the change
  **222/222**. Both Date.UTC and setUTCFullYear are exercised. Node agrees
  with **20/20** ordinary controls but returns NaN for the extreme
  cancelling examples, so those are not counted as Node conformance.
- The existing month-overflow oracle remains **50/50**; Date offset,
  end-of-day and legacy-overflow oracles remain **784/784**, **1,728/1,728**
  and **78/78**, respectively.
- A targeted `-fsanitize=undefined,float-cast-overflow` build of only
  `BuiltinsDate.cpp`, linked with the normal remaining objects, passes both
  month oracles without sanitizer reports. This is not a full sanitized
  build of the engine.
- `make -j2 test`: **628/628** engine suites and **114/114** cross-origin
  checks passed, including `tests/suites/603-date-negative-month-quotient.cpp`.
- `TZ=UTC python3 tools/conformance/run_test262.py --jobs 2 --binary before=build/litebird-before-603 --binary after=build/litebird built-ins/Date`:
  pinned test262 **599/610 → 599/610**, no gains or losses.
- `make js-conformance`: **1,153/1,158**, unchanged from the baseline;
  everyday probes **90/90**. `check_suites.py` and `check_docs.py` pass.

Remaining: months outside signed 64-bit range still use floating division.
The existing ±400,000 year guard is not the exact finite-time-value boundary
required by MakeDay. Other date arithmetic and timezone paths are not fixed
here.
