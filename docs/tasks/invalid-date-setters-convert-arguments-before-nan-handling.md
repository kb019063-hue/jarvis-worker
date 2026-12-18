# Invalid Date setters convert arguments before NaN handling since Phase 506

**Invalid Date setters convert arguments before NaN handling since Phase 506** ([phase](docs/phases/506-invalid-date-setters-convert-first.md), [finding](docs/findings/506-invalid-date-skipped-setter-conversion.md)): the shared helper returned before any conversion on invalid non-FullYear receivers, suppressing hooks and exceptions. It now snapshots the time, converts supplied arguments in order, and only then returns NaN without overwriting hook mutations. FullYear recovery uses calendar +0 rather than LocalTime(+0), preserving midnight defaults outside UTC.

## Files

`src/js/BuiltinsDate.cpp`, `tests/suites/506-invalid-date-setter-conversion.cpp`

## Described in

ECMA-262 Date setter algorithms; Phase 493's remaining invalid-Date setter task

## Note

Closed for these 14 methods: 222 focused checks pass in UTC, New York and Kolkata; test262 shared-setter directories 171 → 195/195, full Date 555 → 579/610, 24 fixed and zero lost. Node 26.13.1 differs on four FullYear snapshot cases; expectations follow the standard, not those outputs. Parsing, timezone algorithms, missing Symbol.toPrimitive and realms remain separate.

## Struck in Phase 1201

`make verify-done-rows` asks this row's question of the engine — `h NaN` — and that is Node v22.22.3's answer. The row of `AGENTS.md` is struck through ([phase](../phases/1201-rows-that-were-done.md), [finding](../findings/1201-rows-that-were-done.md)).
