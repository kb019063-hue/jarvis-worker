# Finding 1343 — The 400,000-year guard refused finite dates

**Severity:** wrong answers (`NaN` for finite dates), in a range no
ordinary page reaches; exact-equality visible to any script that asks.

`make_time` refused every date whose balanced year passed +-400,000,
whatever the day and time components said. Measured against integer
arithmetic and the reference engine, that refusal is wrong for the whole
window the reference accepts: a balanced year of 500000 with a day or hour
count cancelling it back to the epoch, the range maximum or the range
minimum is a finite date, and Node/V8 answers it exactly (binary search
puts its raw-argument bounds at year +-1000000 and month +-10000000,
composed balanced bounds [-1833334, 1833333]; both bounds measured at
their edges, accepted inside and `NaN` one step outside).

Phase 1343 replaces the bare cutoff with the measured window past the
400000 zone the earlier phases settled, leaving the
cancelling-month behaviour of Phases 594 and 1332 untouched. Evidence:
332/332 oracle readings against integer arithmetic and the window on this
tree (244/332 on `main`, the 88 changed readings all `NaN` there), Node in
agreement on all 126 portable readings, a 136-reading suite, test262 Date
602/610 paired with 0 gained and 0 lost, and every corpus at its
documented total.

Two reference behaviours are recorded rather than followed. For very
negative balanced years V8's day count is a day late against integer
arithmetic (in-range negative years agree); the engine answers the exact
value, which differs from `main`'s `NaN` there exactly as the cancelling
months of Phase 594 differ from V8's `NaN`. And the setter door with a
cancelling hour is `NaN` in both engines, so it is unchanged.
