# `Date.prototype.toJSON` is generic since Phase 489

**`Date.prototype.toJSON` is generic since Phase 489** ([phase](docs/phases/489-date-tojson-is-generic.md), [finding](docs/findings/489-date-tojson-bypassed-the-receiver.md)): it previously required a Date slot and formatted that slot directly, bypassing overridden `toISOString` and numeric conversion hooks. It now performs ToObject, ToPrimitive with the number hint, returns null only for a non-finite Number, and invokes the receiver's `toISOString` with no arguments, preserving its result and exceptions.

## Files

`src/js/BuiltinsDate.cpp`, `tests/suites/489-date-tojson-is-generic.cpp`

## Described in

ECMA-262 §21.4.4.37; test262 `built-ins/Date/prototype/toJSON`

## Note

Closed for this dispatch defect: 39 checks match Node v22.22.3; test262 toJSON 5 → 13/13, Date plus JSON.stringify 587 → 595/677, 8 fixed and 0 lost. Other Date/JSON and shared ToPrimitive-helper gaps remain separate.
