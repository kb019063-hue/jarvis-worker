# Date.prototype[Symbol.toPrimitive] exists since Phase 518

**Date.prototype[Symbol.toPrimitive] exists since Phase 518** ([phase](docs/phases/518-date-symbol-to-primitive.md), [finding](docs/findings/518-date-primitive-method-was-missing.md)): the shared conversion helper's Date-class string-first workaround was not a real, inheritable or borrowable method. The prototype now exposes the generic OrdinaryToPrimitive algorithm with exact hint/receiver validation, lazy method lookup, original receiver, zero call arguments and the specified metadata. The three-line Date-class fallback is removed, so null/undefined opt-out uses ordinary number-first conversion.

## Files

`src/js/BuiltinsDate.cpp`, `src/js/JsOps.cpp`, `tests/suites/518-date-symbol-to-primitive.cpp`

## Described in

ECMA-262 Date.prototype[Symbol.toPrimitive] and OrdinaryToPrimitive; Phase 506's remaining Date gap

## Note

Closed for this method: 93 checks match Node v22.22.3; same-base test262 Date 579 → 593/610, 14 fixed and zero lost; method directory 4 → 18/18. Non-nullish noncallable exotic methods in the shared GetMethod path, Date parsing/formatting, Temporal and realms remain separate.

## Struck in Phase 1201

`make verify-done-rows` asks this row's question of the engine — `function` — and that is Node v22.22.3's answer. The row of `AGENTS.md` is struck through ([phase](../phases/1201-rows-that-were-done.md), [finding](../findings/1201-rows-that-were-done.md)).
