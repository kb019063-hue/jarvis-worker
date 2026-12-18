# Symbol wrappers lacked Symbol.prototype[Symbol.toPrimitive] until Phase 570

**Symbol wrappers lacked Symbol.prototype[Symbol.toPrimitive] until Phase 570** ([phase](docs/phases/570-symbol-to-primitive.md), [finding](docs/findings/570-symbol-to-primitive-missing.md)): `typeof Object(Symbol())[Symbol.toPrimitive]` was `undefined`; ToPropertyKey therefore used the inherited `toString` and got the display string rather than the wrapped Symbol. Phase 538 had fixed preservation when conversion produces a Symbol but could not manufacture this missing exotic method.

## Files

`src/js/BuiltinsObject.cpp` (Symbol prototype installation), `tests/suites/570-symbol-to-primitive.cpp`

## Described in

Phase 538 wrapper probes; ECMA-262 Symbol.prototype[Symbol.toPrimitive]

## Note

Fixed in Phase 570: installs the branded `[Symbol.toPrimitive]` method (length 1, non-writable/non-enumerable/configurable, non-constructor) that returns the wrapped Symbol for primitive or boxed receivers and throws for others, verified by node-matched probes and ToPropertyKey preservation checks.

## Verified, not struck in Phase 1201

`make verify-done-rows` asks this row's question of the engine — `THROW TypeError` — and that is
Node v22.22.3's answer, so the defect this row names is gone. It is left open for room, not for doubt: the strike costs 112 bytes and the merged `AGENTS.md` keeps 227 in hand.
([phase](../phases/1201-rows-done.md), [finding](../findings/1201-rows-done.md)).
