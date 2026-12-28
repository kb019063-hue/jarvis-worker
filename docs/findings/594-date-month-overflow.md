# Finding 594 — Month normalization could cast infinity to int

**Severity:** undefined behavior on extreme Date component input.

`Date.UTC(2000, Number.MAX_VALUE, 1)` reached a floating-to-integer cast after
`floor(month / 12) * 12` overflowed to infinity. Instrumenting the baseline
`BuiltinsDate.cpp` with `-fsanitize=undefined,float-cast-overflow` reports an
out-of-range conversion for both signs. Even when finite, the same subtraction
can lose the remainder for large months; `2^56` has remainder four but the
baseline produces zero.

The normalized year is checked before casting, and a signed `fmod` remainder
is normalized into 0–11. The existing year guard is unchanged. The focused
oracle `python3 tools/conformance/verify_date_month_overflow.py` improves
**38/50 → 50/50** against independent integer calendar arithmetic; Node agrees
with **28/28** ordinary and non-cancelling controls, but rejects the extreme
cancelling examples. The targeted sanitized fixed file reports no errors on
the witnesses or oracle. Pinned Date test262 remains **599/610**.

This is not a complete MakeDay rewrite: the existing year cutoff and rounding
of very large negative month quotients remain limitations. Phase 594 discusses
why the original year/day cancellation hypothesis was not a valid basis for
removing the cutoff.
