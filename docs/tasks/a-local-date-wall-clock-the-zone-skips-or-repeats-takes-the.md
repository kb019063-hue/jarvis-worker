# A local Date wall clock the zone skips or repeats takes the offset from before the transition since Phase 615

**A local Date wall clock the zone skips or repeats takes the offset from before the transition since Phase 615** ([phase](docs/phases/615-local-wall-clock-disambiguation.md), [finding](docs/findings/615-the-wall-clock-that-was-on-the-wrong-side.md)): `from_local` guessed the offset by reading the wall clock as an instant and correcting once, a fixed-point search that lands on the *later* instant of a repeated wall clock and the *earlier* one for a clock that never happens — ECMA-262 §21.4.1.9 says the opposite for both and names the two cases (2017-11-05 01:30 is UTC-04, 2017-03-12 02:30 is UTC-05, i.e. 03:30 EDT). Every local entry point reaches it: both constructors, `Date.parse` of an offset-less form, and the six local setters. Now every candidate offset whose instant really shows the wall clock is collected, the earliest wins (the repeated case) and, where none does (the skipped case), the offset in force before the transition. The ordinary path is unchanged and cheap: three `localtime_r` calls unless the wall clock is within a day of a transition.

## Files

`src/js/BuiltinsDate.cpp`, `tests/suites/615-local-wall-clock-disambiguation.cpp`

## Described in

Date local-time conversion since Phase 580; ECMA-262 §21.4.1.9 (`UTC ( t )`)

## Note

Closed for disambiguation: the new suite is **20/20** and Node v22.22.3 answers the same 20 checks alike, while the previous engine fails 5 of them; 13,392 wall clocks over 2019–2024 in twelve zones (New York, London, Sydney, Lord Howe, Chatham, Santiago, São Paulo, Casablanca, Dublin, Jerusalem, Havana, Tehran) differ from Node on **0** where the previous engine differed on 4–6 in each zone with a transition; test262 **15,399/15,686 unchanged**, JS conformance **1,153/1,158**, DOM **678/678**, `make test` **647/647** and `114/114`. Still open: the offset comes from the C library, so no IANA data of its own, no historical sub-minute offsets, and formatting still prints the C abbreviation. The row this phase was claimed for — *Date month quotient beyond int64* — measured **empty**: above 2^63 every representable month is a multiple of 2048, its exact quotient is never near a rounding boundary, and 570,000 sampled months found **0** differences, so Phase 603 already covered the whole range where the two paths can disagree.
