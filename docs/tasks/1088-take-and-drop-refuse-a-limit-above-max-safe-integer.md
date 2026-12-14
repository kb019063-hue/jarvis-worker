# `take` and `drop` refuse a limit above `MAX_SAFE_INTEGER`

`take` and `drop` accept any non-negative limit, and 6 test262 tests
fail for the missing cap (3 `built-ins/Iterator/prototype/take`, 3
`drop`): `limit-rangeerror.js` expects a `RangeError` for
`Number.MAX_SAFE_INTEGER + 1`, and the effect-order and
close-on-failure tests trip over the same hole on their way through.

The rule, probed in Chromium 158: `ToNumber` first (abrupt closes and
rethrows), `NaN` is a `RangeError`, a truncated integer below zero is a
`RangeError` — and a finite number above 2^53 - 1 is a `RangeError`
*before* truncation, so `2^53 - 0.5` is refused even though it
truncates to `MAX_SAFE_INTEGER`. `Infinity` is exempt and stays
unbounded (`take(Infinity)` yields everything); `MAX_SAFE_INTEGER`
itself, `-0.5`, `null` and the coercible rest stay valid. Every
failure closes the underlying iterator first. All of it lives in the
shared `validate_limit_or_close` in `src/js/BuiltinsIterator.cpp`, so
one clause mends both methods.

## Files

`src/js/BuiltinsIterator.cpp` (the shared limit validator),
`tests/suites/1088-*.cpp`

## Described in

`sec-iterator.prototype.take`, `sec-iterator.prototype.drop`; test262
`built-ins/Iterator/prototype/{take,drop}/*`;
`tools/conformance/run_test262.py`; Chromium 158 via
`tools/watch/chrome.sh`

## Note

The oracle is Chromium, not Node: the untruncated cap and the
`Infinity` exemption are observable there and asserted nowhere else.
Probe the boundary values there first — `MAX_SAFE_INTEGER` ±, `2^53 -
0.5`, `1e30`, infinities — then pin them in the suite.
