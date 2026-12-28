# Finding 615 — The wall clock was on the wrong side of the transition

**Severity:** every Date built, parsed or set from local fields is an hour off,
twice a year, in every zone that has a daylight-saving transition — and the
error is an hour in the *wrong direction* in each of the two cases, so it is
not a rounding or a preference but a wrong instant.

Converting a local wall clock to UTC asked the C library for the offset *at
the wall clock read as if it were an instant*, subtracted it, and asked again
at the result. That is a fixed-point iteration, and a DST transition has two
sides; the iteration starts on the wrong one in both cases it matters:

- **A wall clock that never happens** (a forward transition, 02:00 → 03:00).
  The wall clock read as an instant is already *after* the transition, so the
  offset found is the new one, and the answer is an hour early.
- **A wall clock that happens twice** (a backward transition, 02:00 → 01:00).
  The same reasoning lands on the *second* of the two instants, where
  ECMA-262 §21.4.1.9 says the first.

The specification writes both cases out by name:

> 1:30 AM on 5 November 2017 in America/New_York is repeated twice (fall
> backward), but it must be interpreted as 1:30 AM UTC-04 instead of 1:30 AM
> UTC-05.
>
> 2:30 AM on 12 March 2017 in America/New_York does not exist, but it must be
> interpreted as 2:30 AM UTC-05 (equivalent to 3:30 AM UTC-04).

The engine answered `06:30Z` and `06:30Z` for those two; it now answers
`07:30Z` and `05:30Z`, which is what Node v22.22.3 answers.

**Why it was invisible.** The two wrong answers are each *one* wrong instant
per transition per year, and both are still perfectly valid instants: nothing
throws, no date goes invalid, and every ordinary probe passes. What finds them
is a probe that starts from a wall clock which is not one the zone shows, and
the only wall clocks that qualify are the ones a transition makes. A suite
that walks whole days, or samples hours 0–23 at random over ordinary dates,
sees nothing.

**Why it was more than one call site.** `from_local` is the single inverse for
the local field constructor, `Date.parse` of any offset-less form, and all six
local setters (`setHours`, `setMinutes`, `setSeconds`, `setMilliseconds`,
`setDate`, `setMonth`, `setFullYear`), plus Annex B's `setYear`. Fifteen entry
points were wrong together, and a fix at any one of them would have left the
other fourteen.

**Why the obvious fix is not enough.** A one-round correction cannot tell
"the offset is what the wall clock says" from "the offset is what the wall
clock *before* the transition says" — both are fixed points of the iteration
in the repeated case, and neither is in the skipped case. The answer has to be
the *set* of candidate offsets with the instant each implies, checked against
the zone, and then §21.4.1.9's rule applied to that set: the earliest instant
that really reads as the requested wall clock, or, when none does, the offset
that was in force before the clock was skipped.

**Measured, not assumed.** 13,392 wall clocks over 2019–2024 in twelve zones
differ from Node on `4–6` each before the change, in every zone that has a
transition, and on `0` after it in all twelve. The eleven other zones include
a 30-minute transition (Lord Howe), a 45-minute-from-UTC base (Chatham),
midnight transitions (Tehran, Havana, Santiago) and southern-hemisphere dates.

**And a premise that was wrong.** This pull request was claimed as Phase 615,
*Date month quotient beyond int64*. Measured, that work is empty: above 2^63
every representable month is a multiple of 2048, its exact quotient never
reaches a rounding boundary, and Phase 603's int64 range is exactly the range
where the float path and the specification can disagree. 570,000 sampled
months above 2^63 found no difference. A task row can name a defect that is
not there; the measurement is what decides, and it is cheaper before the code
than after it.
