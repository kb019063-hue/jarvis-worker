# `take` and `drop` had no upper limit

**Finding 1088, Phase 1088.** The shared take/drop limit validator
checked only the bottom: `NaN` and negatives threw `RangeError`, but
any finite number above `MAX_SAFE_INTEGER` sailed through, and 6
test262 tests failed for the missing cap — `limit-rangeerror.js` in
each of `take` and `drop`, plus the effect-order and close-on-failure
tests that route through the same hole. The engine's own 531 suite had
pinned the hole as behavior, asserting `take(MAX_SAFE_INTEGER + 1)`
yields everything.

The shape that matters is where the cap is read: off the untruncated
`ToNumber` result, not the truncated integer. Chromium 158 refuses
`2^53 - 0.5` — which truncates to exactly `MAX_SAFE_INTEGER` — while
`Infinity` is exempt and stays unbounded (`take(Infinity)` yields the
whole iterator, `drop(Infinity)` the empty one). So the new clause
sits after the negative check and reads the number as converted:
finite and above 2^53 - 1 closes the underlying iterator and throws.
One clause mends both methods, and the 531 pins were rewritten to the
spec answers in the same commit.
