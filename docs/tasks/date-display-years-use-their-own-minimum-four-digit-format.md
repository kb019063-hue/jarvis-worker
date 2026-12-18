# Date display years use their own minimum-four-digit format since Phase 561

**Date display years use their own minimum-four-digit format since Phase 561** ([phase](docs/phases/561-date-display-years.md), [finding](docs/findings/561-date-display-used-iso-years.md)): UTC/GMT displays incorrectly reused ISO signed-six-digit years, while local date displays left negative years unpadded. A dedicated display-year helper emits a minus only for negative years and pads the absolute year to at least four digits; the ISO formatter stays unchanged.

## Files

`src/js/BuiltinsDate.cpp`, `tests/suites/561-date-display-years.cpp`

## Described in

Formatting gap left by Phases 518/551; ECMA-262 DateString and Date.prototype.toUTCString

## Note

Closed for display-year spelling: 236 checks pass in the plain engine, canonical ASan/UBSan engine and Node across UTC, New York and Kolkata; baseline fails 57/59/55. Date test262 595 → 598/610, three gained and zero lost. Legacy parsing, other ISO validation, timezone algorithms, locale support, realms and Date metadata/alias identity remain separate.

## Struck in Phase 1201

`make verify-done-rows` asks this row's question of the engine — `-000001-01-01T00:00:00.000Z` — and that is Node v22.22.3's answer. The row of `AGENTS.md` is struck through ([phase](../phases/1201-rows-that-were-done.md), [finding](../findings/1201-rows-that-were-done.md)).
