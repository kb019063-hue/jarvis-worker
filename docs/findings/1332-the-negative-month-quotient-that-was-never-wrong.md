# Finding 1332 — The large-negative month quotient was excluded, not wrong

**Severity:** none in the engine; a blind spot in the oracle.

Phase 594 left a named limitation: for very large negative months,
`make_time`'s binary64 division by 12 can round before the floor, giving a
wrong balanced year in cancelling cases, and the month oracle excluded
those inputs (negative exponents from 56 up). The code comment repeated it:
larger months "retain the existing approximate path".

Measured in Phase 1332, the limitation does not occur. Over cancelling
cases that name the year from the exact integer quotient — powers of two
from 2^53 to 2^70 on both signs, sampled months at 63 to 119 bits on both
signs, asked through `Date.UTC` and `setUTCFullYear` — the engine agrees
with exact integer division everywhere: **196/196** readings in the
extended oracle, on a binary built from `main` at `1c5fed9` exactly as on
this phase's tree, and 0 disagreements in a 2,736-reading sampled probe on
the `main` binary before the oracle was extended.

The reason is arithmetic, not luck. The month reaching the division is an
integer-valued double of at least 2^63, hence a multiple of a spacing of
2048 or more; its exact quotient by 12 is within 1 of an integer whose own
spacing is at least 128, so the rounded quotient and the exact quotient
rounded to a double are the same number. The halfway tie that could
separate them needs a month equal to 12 times a half-spacing point plus a
remainder under 12, which no integer-valued double at that spacing is.

What this phase changes is the record, not the arithmetic: the oracle no
longer excludes the negative side, a suite holds 62 of the witnesses, and
the `make_time` comment says the path is exact and why. Node still answers
`NaN` for the cancelling cases (its year argument leaves its range before
the cancellation), so the oracle remains integer arithmetic with Node held
to the ordinary controls — the arrangement Phase 594 settled.

Still open, from the same row: the +-400,000 year guard is not MakeDay's
exact finite-time-value boundary. That is a separate question, recorded
there and not moved here.
