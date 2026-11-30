# Finding 570: Symbol.prototype[Symbol.toPrimitive] was missing

## Summary

ECMA-262 §20.4.3.4 defines `Symbol.prototype[Symbol.toPrimitive]` as a function that returns the Symbol's value. The engine did not install it, so `Object(Symbol())[Symbol.toPrimitive]` was `undefined`. Wrapper-to-primitive conversion then used `toString`, and `ToPropertyKey` stringified wrappers to display strings rather than preserving the Symbol.

## Root cause

Symbol prototype setup in `src/js/BuiltinsObject.cpp` defined `toString`/`valueOf`/`description` but omitted the `@@toPrimitive` entry. The shared `js_to_primitive` helper was correct (checks `@@toPrimitive` first, validates callable, throws for non-callable non-nullish) but never found a hook on wrappers.

## Fix

Install the method on `realm.symbol_proto` with the spec-required metadata: name `[Symbol.toPrimitive]`, length 1, not a constructor, descriptor non-writable/non-enumerable/configurable. Implementation unwraps primitive or object-wrapped Symbol, else throws the spec TypeError message.

## Regression coverage

`tests/suites/570-symbol-to-primitive.cpp` verifies presence, descriptor, name/length, primitive/wrapped identity for any hint, invalid-receiver TypeErrors, and `ToPropertyKey` preservation. Fails on pre-fix tree (undefined method), passes after.

## Verification

- `make test` 595/595
- Node v22.22.3 oracle matches all assertions
- `build/litebird --run-js` descriptor and conversion checks pass
- `python3 tools/ci/check_docs.py` / `check_suites.py` 0 failures

## Remaining scope

No further work in this finding. Broader Symbol/ToPropertyKey improvements are tracked separately.
