# Finding 560: Synchronous generators had `null` prototypes, own `.next`/`.return`/`.throw` closures, and an unimplemented `GeneratorFunction` constructor

## Summary

Synchronous generator objects previously used a `null` prototype with per-instance `.next`, `.return`, and `.throw` closures, while `%GeneratorPrototype%` (`GeneratorFunction.prototype.prototype`) was an empty `%Object.prototype%` stub without methods, inheritance from `%IteratorPrototype%`, or a `.constructor` link. Sync generator functions did not allocate their own `.prototype`, `GeneratorFunction` was a no-op stub that did not inherit from `Function`, and `eval_super_call` discarded callable function return values (`built.is_function()` with null `object_val`), breaking `class Sub extends GeneratorFunction` and `class Sub extends Function`.

## Root cause

1. **Missing `%GeneratorPrototype%` chain and brand-checked shared methods (`src/js/JsInterpreter.cpp`, `src/js/JsEval.cpp`)**: `init_language_builtins()` set `%GeneratorFunction.prototype%.prototype` to an ordinary object inheriting `%Object.prototype%` without `next`/`return`/`throw`/`constructor`, and added a spurious `"Symbol.toStringTag"` key on `%GeneratorFunction.prototype%` (alongside non-configurable `@@toStringTag` on `%GeneratorPrototype%`). `make_generator()` left sync generator `cell->prototype == nullptr` and installed three per-instance bound closures on every generator object. Sync generator functions (`node->is_generator && !node->is_async`) skipped creating their own `.prototype` in `make_function()`.
2. **Broken `try..finally` propagation for `generator.return()` (`src/js/JsEval.cpp`)**: `exec_try` swallowed non-normal flows (`return`/`break`/`continue`) returned by a `finally` block when catching `GeneratorReturnException` instead of overriding the completion as ECMA-262 §14.15.3 requires.
3. **Unimplemented `GeneratorFunction` constructor and `eval_super_call` (`src/js/JsInterpreter.cpp`, `src/js/JsEval.cpp`)**: `GeneratorFunction` ignored all arguments and returned `undefined` while not inheriting `%Function%`. When calling `super(...)` inside `class Sub extends Function` or `class Sub extends GeneratorFunction`, `eval_super_call` only checked `built.object_val`, ignoring `built.is_function()`, and `Function` / `GeneratorFunction` ignored `new.target`'s prototype.

## Fix

- Added GC-rooted `m_generator_proto` (`JsInterpreter.hpp` / `JsInterpreter.cpp`) inheriting `%IteratorPrototype%` (`Iterator.prototype`), exposing configurable `constructor` (`%GeneratorFunction.prototype%`), configurable `@@toStringTag: "Generator"`, and shared non-constructible `JsInterpreter::generator_next`, `generator_return`, and `generator_throw` methods with `ObjectClass::Generator` + `!frame->is_async` brand checks.
- Sync generator functions now create an own writable, non-enumerable, non-configurable `.prototype` inheriting `%GeneratorPrototype%` in `make_function()`; `make_generator()` sets a sync generator instance's prototype to `callee.prototype` (falling back to `%GeneratorPrototype%` when deleted or non-object-like) and omits per-instance `.next`/`.return`/`.throw`. Generator iterator results (`generator_result_object`) now use `define_property`.
- Implemented `GeneratorFunction` inheriting from `Function`, validating parameter lists and body via `JsLexer` / `JsParser`, compiling `(function* anonymous(...){...})`, and assigning `new_target.prototype` on both `Function` and `GeneratorFunction` constructions.
- Updated `exec_try` to return abrupt flows from `finally` blocks during `GeneratorReturnException`, and updated `eval_super_call` (`built.is_function()`) so `super(...)` returns callable derived `Function` / `GeneratorFunction` subclasses.
- Updated `tests/suites/363-generator-gc-reclaims-frames-and-threads.cpp:83` from unbound `it.next` to `it.next.bind(it)` to match standard `%GeneratorPrototype%.next` receiver semantics, and added `tests/suites/560-generator-prototype.cpp`.

## Verification

- `make -j"$(nproc)" test` (merged tree): **592 / 592** engine suites + **114 / 114** cross-origin checks pass.
- Two-binary `run_test262.py` (`build/litebird` vs `1e615e7` baseline): **37,275 -> 37,452 / 47,967** (`+177` gained, **0 lost** across `built-ins`, `language`, `annexB`; `0` lost on `intl402`); `built-ins/GeneratorPrototype` **61/61 (100.0%, +15)**, `built-ins/GeneratorFunction` **21/23 (91.3%, +12)**, `language/expressions/generators` **289/290 (99.7%, +5)**, `language/statements/generators` **266/266 (100.0%, +5)**, `built-ins/Iterator` **417/684 (+102)** (`285 -> 387 / 398` across ES2025 `from`/`prototype` helper dirs).
- `make conformance` (`1973/1973`), `make js-conformance` (`1154/1158`), `make dom-conformance` (`678/678`), `make url-conformance` (`1188/1188`), `make wpt` (`9570/9824`, `0` unlisted), `make verify-bytecode` (`253/253` agree, `8/8` refused), `make verify-promise-iterators` (`34/34`), `make verify-collection-iterators` (`33/34`), `make verify-gc-stress`, `make diff-trees`, `make gc-oracle`, `verify_gc_residue.py` (`22/22` flat), and ASan+UBSan verification all pass.

See [Phase 560](../phases/560-generator-prototype-and-generator-function.md).
