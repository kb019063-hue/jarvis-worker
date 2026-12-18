# `Date.prototype.toJSON` is generic since Phase 489

**`Date.prototype.toJSON` is generic since Phase 489** ([phase](docs/phases/489-date-tojson-is-generic.md), [finding](docs/findings/489-date-tojson-bypassed-the-receiver.md)): it previously required a Date slot and formatted that slot directly, bypassing overridden `toISOString` and numeric conversion hooks. It now performs ToObject, ToPrimitive with the number hint, returns null only for a non-finite Number, and invokes the receiver's `toISOString` with no arguments, preserving its result and exceptions.

## Files

`src/js/BuiltinsDate.cpp`, `tests/suites/489-date-tojson-is-generic.cpp`

## Described in

ECMA-262 §21.4.4.37; test262 `built-ins/Date/prototype/toJSON`

## Note

Closed for this dispatch defect: 39 checks match Node v22.22.3; test262 toJSON 5 → 13/13, Date plus JSON.stringify 587 → 595/677, 8 fixed and 0 lost. Other Date/JSON and shared ToPrimitive-helper gaps remain separate.

## Struck in Phase 1201

`make verify-done-rows` asks this row's question of the engine — `x`, `THROW TypeError` — and that is Node v22.22.3's answer. The row of `AGENTS.md` is struck through ([phase](../phases/1201-rows-that-were-done.md), [finding](../findings/1201-rows-that-were-done.md)).
