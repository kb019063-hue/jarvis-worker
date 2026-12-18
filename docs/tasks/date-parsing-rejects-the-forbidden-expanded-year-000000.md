# Date parsing rejects the forbidden expanded year -000000 since Phase 551

**Date parsing rejects the forbidden expanded year -000000 since Phase 551** ([phase](docs/phases/551-date-negative-zero-year.md), [finding](docs/findings/551-date-negative-zero-year-was-accepted.md)): multiplying the parsed integer year by its sign erased the distinction from valid year zero. After recognizing the existing ISO grammar, the parser now returns recognized NaN for a negative sign and zero year, preventing legacy fallback; valid positive zero and nonzero expanded years are unchanged.

## Files

`src/js/BuiltinsDate.cpp`, `tests/suites/551-date-negative-zero-year.cpp`

## Described in

Date parsing gap left by Phases 493/506/518; ECMA-262 Expanded Years; test262 Date parse/constructor year-zero cases

## Note

Closed in this ISO path: 111 checks pass in UTC, New York and Kolkata, 63 fail on baseline; Date test262 593 → 595/610, two gained and zero lost. Node v22.22.3 differs on eight date-only legacy-policy cases, documented rather than called a conformance gain. General legacy parsing, other ISO validation, timezone algorithms, formatting and realms remain separate.

## Struck in Phase 1201

`make verify-done-rows` asks this row's question of the engine — `NaN` — and that is Node v22.22.3's answer. The row of `AGENTS.md` is struck through ([phase](../phases/1201-rows-that-were-done.md), [finding](../findings/1201-rows-that-were-done.md)).
