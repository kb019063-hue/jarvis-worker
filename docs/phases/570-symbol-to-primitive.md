# Phase 570: Symbol wrappers expose Symbol.prototype[Symbol.toPrimitive]

## What was wrong

`typeof Object(Symbol())[Symbol.toPrimitive]` was `undefined`. The Symbol prototype installed `toString`, `valueOf`, and the `description` getter but had no `@@toPrimitive` entry. ECMA-262 §20.4.3.4 requires `Symbol.prototype[Symbol.toPrimitive]` to be a built-in method that returns the wrapped Symbol.

Without it, `js_to_primitive` in `src/js/JsOps.cpp` fell back to ordinary `toString`/`valueOf` for wrapper objects. `ToPropertyKey` therefore stringified a Symbol wrapper to `"Symbol(...)"` instead of preserving the Symbol, failing the wrapper probes added in Phase 538.

## What changed

`src/js/BuiltinsObject.cpp` now installs `Symbol.prototype[Symbol.toPrimitive]` as a non-constructor method with name `[Symbol.toPrimitive]`, length 1, descriptor `{writable:false, enumerable:false, configurable:true}`. The implementation is branded: `this` may be a Symbol primitive or a Symbol wrapper object (via `js_wrapped_primitive`); otherwise it throws `TypeError: Symbol.prototype [ @@toPrimitive ] requires that 'this' be a Symbol`. On valid `this` it returns the underlying Symbol value, ignoring the hint argument, matching Node v22.22.3. The method is created with `js_make_method` so it has correct `length`/`name` and no `prototype`.

## Verification

New suite `tests/suites/570-symbol-to-primitive.cpp` (595 suites total) checks:
- method exists on `Symbol.prototype`, same identity via wrapper prototype, `length 1`, `name "[Symbol.toPrimitive]"`, `prototype` absent
- descriptor `configurable:true, enumerable:false, writable:false`
- primitive and wrapped receivers return the exact Symbol for any hint
- invalid receivers (`{}`, `null`, `undefined`, number, string) throw with `requires that 'this' be a Symbol`; `Symbol.iterator` as `this` succeeds
- `ToPropertyKey` via wrapper preserves the Symbol (`hasOwnProperty`/`[]`/`=`), `String(wrapper)` still throws

Node oracle: `node -e` confirms `typeof`/`length`/`name`/`call`/`descriptor`/`ToPropertyKey` match. `build/litebird --run-js` passes all checks. `make test` 595/595. `python3 tools/ci/check_docs.py` and `check_suites.py` 0 failures. No other phase claimed `BuiltinsObject.cpp` for this symbol.

## What is still open

Other Symbol gaps remain separate (e.g., missing well-known symbol registry details). This phase only adds the specified exotic method.
