# Date end-of-day checks every fractional digit since Phase 574

**Date end-of-day checks every fractional digit since Phase 574** ([phase](docs/phases/574-date-end-of-day.md), [finding](docs/findings/574-date-end-of-day.md)): for otherwise recognized 24-hour date-times, nonzero minutes, seconds or any fractional digit return NaN without legacy fallback. Zero end-of-day and ordinary-hour millisecond truncation remain intact; fractions beyond three digits are an implementation extension.

## Files

`src/js/BuiltinsDate.cpp`, `tests/suites/574-date-end-of-day.cpp`, `tools/conformance/verify_date_end_of_day.py`

## Described in

ISO Date parsing left open by Phase 569

## Note

Closed for end-of-day components: arithmetic and Node **1,188/1,728 → 1,728/1,728**, pinned Date test262 **598/610 unchanged**. Other ISO and legacy parsing remain open.

## Struck in Phase 1201

`make verify-done-rows` asks this row's question of the engine — `1577923199999` — and that is Node v22.22.3's answer. The row of `AGENTS.md` is struck through ([phase](../phases/1201-rows-that-were-done.md), [finding](../findings/1201-rows-that-were-done.md)).
