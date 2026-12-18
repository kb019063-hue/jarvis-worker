# Date numeric timezone offsets are range-checked since Phase 569

**Date numeric timezone offsets are range-checked since Phase 569** ([phase](docs/phases/569-date-offset-ranges.md), [finding](docs/findings/569-date-offset-ranges.md)): otherwise recognized date-time strings no longer accept hours above 23 or minutes above 59 as arithmetic offsets; the recognized invalid result cannot fall through to legacy parsing. The existing colonless extension is checked too.

## Files

`src/js/BuiltinsDate.cpp`, `tests/suites/569-date-offset-ranges.cpp`, `tools/conformance/verify_date_offset_ranges.py`

## Described in

Date parsing validation left open by Phase 561

## Note

Closed for numeric-offset ranges: independent arithmetic and Node **256/784 → 784/784**, pinned Date test262 **598/610 unchanged**; other ISO and legacy parsing remain open.

## Struck in Phase 1201

`make verify-done-rows` asks this row's question of the engine — `NaN` — and that is Node v22.22.3's answer. The row of `AGENTS.md` is struck through ([phase](../phases/1201-rows-that-were-done.md), [finding](../findings/1201-rows-that-were-done.md)).
