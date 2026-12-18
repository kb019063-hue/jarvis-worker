# Date component conversions are left to right since Phase 493

**Date component conversions are left to right since Phase 493** ([phase](docs/phases/493-date-components-convert-in-order.md), [finding](docs/findings/493-date-components-used-cpp-argument-order.md)): multi-argument `new Date` and `Date.UTC` passed six ToNumber operations as C++ function arguments, whose order is not guaranteed; the GCC build converted month last. The shared helper now sequences all seven conversions before calendar arithmetic. A throw stops immediately; NaN/infinities still allow later conversions.

## Files

`src/js/BuiltinsDate.cpp`, `tests/suites/493-date-components-convert-in-order.cpp`

## Described in

ECMA-262 Date constructor and Date.UTC; Phase 489's remaining Date failures

## Note

Closed for this ordering defect: 116 checks match Node v22.22.3; same-base test262 Date 551 → 555/610, exactly four order/error tests fixed and zero lost. Date parsing, invalid-Date setter coercion, timezone handling and realm support are separate.

## Struck in Phase 1201

`make verify-done-rows` asks this row's question of the engine — `ymd` — and that is Node v22.22.3's answer. The row of `AGENTS.md` is struck through ([phase](../phases/1201-rows-that-were-done.md), [finding](../findings/1201-rows-that-were-done.md)).
