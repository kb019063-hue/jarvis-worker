# Finding 603 — Large negative month quotients rounded before floor

**Severity:** incorrect Date results for extreme cancelling components.

Binary64 division can round a large negative non-integer month quotient to
the next integer before `floor` is applied. In `Date.UTC` and
`setUTCFullYear`, that changes the balanced year by one and therefore the
returned date. The exact integer floor is now used for months in the signed
64-bit range, then converted to binary64 as MakeDay specifies.

The focused oracle `python3 tools/conformance/verify_date_month_quotient.py`
improves **214/222 → 222/222** against exact integer arithmetic; Node agrees
with **20/20** ordinary controls but rejects the extreme cancelling examples.
Pinned Date test262 remains **599/610**. The targeted sanitized fixed file
reports no errors on the witnesses or oracle.

This is not a complete MakeDay rewrite: months outside signed 64-bit range
still use floating division, and the existing year cutoff remains. Phase 603
discusses those limitations.
