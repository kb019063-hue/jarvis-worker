# The legacy Date year setter exists since Phase 576

**The legacy Date year setter exists since Phase 576** ([phase](docs/phases/576-date-set-year.md), [finding](docs/findings/576-date-set-year-was-missing.md)): `Date.prototype.setYear` was missing, not an alias for `setFullYear`. The new branded length-one method snapshots/localizes DateValue before year conversion, recovers NaN at calendar +0, maps truncated 0–99 to 1900–1999, preserves the snapshot's other fields, and applies UTC/TimeClip.

## Files

`src/js/BuiltinsDate.cpp`, `tests/suites/576-date-set-year.cpp`

## Described in

Remaining legacy Date method gap after Phases 493/506/566; ECMA-262 Annex B Date.prototype.setYear

## Note

Closed for this method: 171 checks pass in the plain and canonical ASan/UBSan engines across UTC, New York and Kolkata; baseline fails 160 per zone. Date plus Annex B Date test262 608 → 622/634, 14 gained and zero lost; setYear 14/14 and Annex B Date 24/24. Node v22.22.3 differs on three snapshot cases, documented rather than weakening expectations. [Phase 580](docs/phases/580-date-timezone-zero.md) ([finding](docs/findings/580-date-offset-zero-was-negative.md)) additionally fixes the getter's negative zero for zero timezone offsets using the specified subtraction: 77 checks pass in plain/canonical ASan/UBSan engines and Node across UTC, London, New York and Kolkata; Date plus Annex B Date 622 → 623/634 in UTC, one gained and zero lost, without changing parsing. General timezone/DST algorithms, historical sub-minute offsets, other parsing/ISO validation, locales, realms and unrelated metadata remain open.

## Struck in Phase 1201

`make verify-done-rows` asks this row's question of the engine — `function 788918400000` — and that is Node v22.22.3's answer. The row of `AGENTS.md` is struck through ([phase](../phases/1201-rows-that-were-done.md), [finding](../findings/1201-rows-that-were-done.md)).
