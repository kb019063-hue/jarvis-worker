# Phase 615 — a local wall clock takes the offset from before the transition

Finding 615. `from_local` converted a local wall clock to UTC by reading the
wall clock as though it were an instant, taking the zone's offset there, and
correcting once:

    double guess = local - local_offset_ms(local);
    return local - local_offset_ms(guess);

That is a fixed-point search, and it answers both of the cases a DST
transition creates with the wrong side of the transition. Where a forward
transition skips a wall clock, the search starts *after* the transition and
returns an instant that reads an hour later than the wall clock asked for.
Where a backward transition repeats one, the search starts on the later of
the two instants. ECMA-262 §21.4.1.9 (`UTC ( t )`) says the opposite, in
words and with the two cases named:

> 1:30 AM on 5 November 2017 in America/New_York is repeated twice (fall
> backward), but it must be interpreted as 1:30 AM UTC-04 instead of 1:30 AM
> UTC-05.
>
> 2:30 AM on 12 March 2017 in America/New_York does not exist, but it must be
> interpreted as 2:30 AM UTC-05 (equivalent to 3:30 UTC-04).

Measured on the previous engine, in `America/New_York`:

| wall clock asked for | correct instant | engine before | engine now |
| --- | --- | --- | --- |
| `2017-03-12 02:30` (skipped) | `2017-03-12T07:30Z` | `2017-03-12T06:30Z` | `2017-03-12T07:30Z` |
| `2017-11-05 01:30` (repeated) | `2017-11-05T05:30Z` | `2017-11-05T06:30Z` | `2017-11-05T05:30Z` |

Both the field constructor, `Date.parse` of an offset-less form, and every
local setter (`setHours`, `setMinutes`, `setDate`, `setMonth`,
`setFullYear`, `setYear`) reach this one function, so all of them move
together: 15 entry points across six setters and three constructors were
wrong on the same two wall clocks every year.

## What changed

`src/js/BuiltinsDate.cpp` gains `local_offsets`, which collects the offsets
the zone may be using for a wall clock. An instant whose local reading is
`local` is `local - offset`, so each candidate offset is a fixed point of
`o -> local_offset_ms(local - o)`; sampling a day either side of the wall
clock and iterating three times finds both sides of a nearby transition.
`local_offset_for_wall_clock` then:

- takes the **earliest** instant among the candidates that really read as the
  wall clock asked for — the repeated case, and one candidate in the ordinary
  case;
- and if none does, the wall clock was skipped, and it takes the offset in
  effect **before** the transition, which is the candidate whose own instant
  reads later than the wall clock asks for.

`from_local` is `local - local_offset_for_wall_clock(local)`, and is still
not TimeClipped: §21.4.1.9 takes any Number, and the transitions at the edge
of the time-value range stay inside it.

The ordinary path is unchanged and cheap: if the wall clock's own offset
agrees with the instants a day either side of it — true for every wall clock
not within a day of a transition — the answer is that offset, three
`localtime_r` calls in all. Only a wall clock near a transition pays for the
candidate scan.

## Verification

- The new suite, `tests/suites/615-local-wall-clock-disambiguation.cpp`,
  pins `TZ=America/New_York`, finds both 2020 transitions from the engine's
  own `getTimezoneOffset` by halving the hour they happen in, and then holds
  every skipped and repeated wall clock to the specification: **20/20 checks
  pass**, and Node v22.22.3 answers every one of the same 20 checks alike.
  On the previous engine the same suite fails 5 of the 20, including both
  cases §21.4.1.9 names and `Date.parse` of a skipped form.
- Independently of the suite, 13,392 wall clocks (every day of 2019–2024 at
  six hours each) were compared with Node in twelve zones — New York,
  London, Sydney, Lord Howe (a 30-minute transition), Chatham (45 minutes
  from UTC), Santiago, São Paulo, Casablanca, Dublin, Jerusalem, Havana and
  Tehran (all of whose transitions are at midnight). The previous engine
  differs from Node on 4–6 wall clocks in each zone that has a transition;
  this one differs on **0 in all twelve**. A second run of 606 constructor,
  setter and parse cases across eight zones is **0 differing**, where the
  previous engine differed on 3 in New York.
- `make -j2 test`: **647/647** engine suites and **114/114** cross-origin
  checks passed (647 after merging `main`, which had landed five more).
- `TZ=UTC python3 tools/conformance/run_test262.py --binary
  before=/tmp/litebird-base --binary now=build/litebird`: pinned test262
  **15,399/15,686 → 15,399/15,686**, 0 gained and 0 lost. `built-ins/Date`
  alone is **599/610** before and after.
- `make -j2 asan-suite SUITE=tests/suites/615-local-wall-clock-disambiguation.cpp`:
  the suite alone in the ASan/UBSan build, **1 suite passed**, no sanitizer
  report. (Not a full sanitized run: CI runs `make asan`.)
- `make js-conformance`: **1,153/1,158** and **90/90** everyday probes,
  unchanged from the baseline; `make dom-conformance`: **678/678**.
- The existing Date oracles are unchanged: month quotient **566/566**, month
  overflow **50/50**.

## What this is not

The offset still comes from the C library's `localtime_r`, so the engine
still has no IANA database of its own: a zone the platform does not know, a
historical sub-minute offset, and the naming of a zone all remain as they
were. The half-hour and 45-minute transitions above are exercised because
the platform's database has them, not because the engine does. Local time
formatting (`toString`, `toTimeString`, `toLocaleString`) still prints the C
library's abbreviation rather than the long name.

## A premise that measured empty

This phase was claimed as *Date month quotient beyond int64* — extend Phase
603's exact `floor(month / 12)` past signed 64 bits. The premise is empty,
and the measurement says where the real boundary is: **2^63, which is where
Phase 603 stopped.**

A binary64 at or above 2^63 is a multiple of 2048, so a month there is
`12k + r` with `r` in `{0, 4, 8}` and `k mod 512` in `{0, 170, 341}` — never
the `255` or `256` that a quotient has to reach for its rounding to be
ambiguous. Above 2^63, `floor(month / 12.0)` and `floor` of the exact
quotient therefore cannot disagree, and 570,000 sampled months from 2^63 to
2^1024 found **0** differences, as did 191,800 sampled as `s * 2^e`. Below
2^63 they do disagree — 3,998 of 44,000 sampled months in `[2^11, 2^63)`,
the largest 432,301,273,155,561,152 — and all of them are inside the range
Phase 603 already computes exactly. The extended oracle
(`tools/conformance/verify_date_month_quotient.py`, 566 checks including 283
beyond int64) passes on the previous engine unchanged, which is what an
empty premise looks like: the row that asked for this work was wrong about
where the defect was, and the work was measured before it was written.
