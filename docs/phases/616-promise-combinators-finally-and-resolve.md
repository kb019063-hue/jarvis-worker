# Phase 616: Promise combinators, `finally`, `resolve`, and subclass GC liveness

Phase 616, finding 616; agent Plover.

## What was wrong

Auditing `built-ins/Promise` in `test262` (`574 / 732`, 78.4%) against ECMA-262 §27.2 and Node v22.22.3 isolated four conformance gaps and two GC/lifetime bugs in `src/js/Promise.cpp`:

1. **Promise combinators (`all`, `allSettled`, `any`, `race`) bypassed capabilities and `then` lookup:**
   When `this` was not a constructor or object, the combinators fell back to `Promise::create_constructor()` instead of failing `NewPromiseCapability(this)` with `TypeError`. They also skipped `Get(C, "resolve")` / callable checks before closing on empty iterators, bypassed `Invoke(nextPromise, "then", ...)` via a native fast-path, omitted spec `remainingElementsCount` starting at `1` (`alreadyCalled` shared guard per element, length `1`, empty name, non-constructible), lacked the intrinsic `%AggregateError%` constructor lookup for `Promise.any`, and stored reaction state without GC tracing over capability/result values.
2. **`Promise.prototype.finally` (§27.2.5.3) ignored `SpeciesConstructor`:**
   `finally` resolved intermediate return values through `Promise::create_constructor()` instead of `SpeciesConstructor(O, %Promise%)`, did not reject non-constructor species results, and failed to follow `ThenFinally` / `CatchFinally` + `valueThunk` / `thrower` semantics (`PromiseResolve(C, onFinally())` followed by one-arg `.then(thunk)`).
3. **`Promise.resolve` (§27.2.4.7.1) and `@@toStringTag`:**
   `Promise::resolve_from` did not throw `TypeError` when `this` was not an object, and returned plain `%Promise%` instances directly even when `x.constructor` was non-object/mutated (such as `null`), breaking `SameValue(xConstructor, C)` checks (`not-a-constructor.js` tests `isConstructor(Promise.resolve)`, unrelated to `x.constructor`). `Promise.prototype[Symbol.toStringTag]` also lacked the `Configurable` attribute.
4. **Subclass `super()` GC use-after-free and raw-stack capability executor pointers:**
   `Promise::create_promise_instance` captured raw `JsObject* cell` inside its `trace_extra` lambda. When `class FooPromise extends Promise` runs `super()` (`JsInterpreter::eval_super_call` in `src/js/JsEval.cpp`), `take_over` copies `from->trace_extra` onto the subclass cell and a later GC sweep frees the temporary parent cell, leaving `trace_extra` with a dangling `JsObject*` that crashed ASan (`heap-use-after-free`) in `Heap::collect_garbage`. Separately, `make_capability_executor` / `Promise::new_capability` captured raw stack pointers `&capability.resolve` and `&capability.reject`, which would dangle if user code retained and later called the executor after `new_capability` returned.

## What changed

- **Unified spec-ordered combinator driver (`run_combinator`, `CombinatorState`, `invoke_then` in `src/js/Promise.cpp`):**
  Calls `Promise::new_capability(this)` first, traces `CombinatorState` (`values`, `resolve`, `reject`, `aggregate_error_ctor`) via a GC-traced `holder` `JsObject`, looks up `this.resolve` before iterating, invokes `next_promise.then(...)` explicitly (`invoke_then`, checking `is_nullish()` before `get_property` because `JsValue::get_property` returns `undefined` on nullish values), maintains `remaining` from `1`, uses non-constructible length-`1` element handlers with shared `already_called` flags, captures `%AggregateError%` for `Promise.any`, and wraps post-iteration `finish_remaining` in `js_capture_throw` so `IfAbruptRejectPromise` rejects without re-closing completed iterators.
- **`Promise.prototype.finally` and `Promise.prototype[Symbol.toStringTag]`:**
  Updated `finally` to compute `SpeciesConstructor(me, intrinsic_promise)`, validate `js_is_constructor(constructor)`, pass non-callable `onFinally` straight to `me.then(onFinally, onFinally)`, build non-constructible `ThenFinally` / `CatchFinally` + `valueThunk` / `thrower` closures calling `Promise::resolve_from(ctor, cb())` and one-arg `.then(thunk)`. Added `PropertyMap::Configurable` to `@@toStringTag`.
- **`Promise::resolve_from`:**
  Rejects non-object receivers (`TypeError`), preserves `x` only when `Promise::is_promise(value)` and `strict_equals(value.get_property("constructor"), constructor)`, fast-paths `%Promise%`, and constructs through `Promise::new_capability(constructor)` otherwise.
- **GC-safe `trace_extra` and `make_capability_executor`:**
  Changed `create_promise_instance`'s `trace_extra` to capture `std::weak_ptr<PromiseData>` rather than raw `JsObject* cell`, and moved `PromiseCapability` in `make_capability_executor` / `Promise::new_capability` into a `std::shared_ptr<PromiseCapability>` rooted by a GC-traced `cap_holder` attached via `executor.set_payload_captured({cap_holder})`.
- **Legacy test receiver fix (`tests/test_suite.cpp`):**
  Updated `js_async_promises_and_json` to call `all_fn.call_with_this(p_ctor, ...)` instead of passing `undefined` as `this`.

## Verification

- **Focused suite (`tests/suites/616-promise-conformance.cpp`, `promise_combinators_finally_and_resolve_conformance`):**
  Covers 19 checks (`12` sync + `7` async): `@@toStringTag` descriptor, `Promise.resolve` receiver/constructor identity checks, `new_capability` capability validation and post-return retained executor `TypeError`, non-constructor combinator receivers, `this.resolve` lookup on empty iterators, `IteratorClose` vs `IfAbruptRejectPromise` ordering, exact `5` `Promise.prototype.then` calls and `7` `FooPromise` constructions in `finally`, `SpeciesConstructor` override, and subclass + combinator survival across `gc()`. Passes `ok 19` identically in `build/litebird --run-js`, `build-asan/litebird --run-js`, and `node --expose-gc` (Node v22.22.3).
- **Sanitizer suite:**
  `make -j2 asan-suite SUITE=tests/suites/616-promise-conformance.cpp` passed (`1 suite(s) passed, each alone`), plus `make asan-js` (**1,153 / 1,158**, **90 / 90** everyday), `make asan-dom` (**678 / 678** + **1,188 / 1,188** URL), `verify_promise_subclass.py --binary build-asan/litebird` (**22 / 22**), `verify_gc_residue.py --binary build-asan/litebird --filter promise` (**6 / 6** flat, 0 drift), and `run_test262.py --binary build-asan/litebird built-ins/Promise` (**614 / 732**, 0 sanitizer reports). Full `make asan` and `make deep` run in CI (`AGENTS.md`).
- **test262 (`2e58f87d8350ad51224617a041c6e041d52f8444`):**
  - `built-ins/Promise`: **574 / 732 (78.4%) → 614 / 732 (83.9%)** (`+42` gained; `-2` on `all/capability-resolve-throws-no-close.js` and `allSettled/capability-resolve-throws-no-close.js` where `IfAbruptRejectPromise` now properly leaves an unhandled rejected promise because the test omits `.catch()`, matching Node v22.22.3 default exit code 1). Of the 118 remaining failures, 83 test unimplemented `Promise.allKeyed` / `allSettledKeyed`, 27 exit 1 on unhandled rejections (per CLI convention), 4 need BigInt, 1 needs Proxy, 1 needs `$262`, plus the 2 `capability-resolve-throws-no-close` unhandled rejections.
  - `make test262` (21 default dirs): **15,400 / 15,686 (98.2%)** (up from 15,391).
  - Async directories (`built-ins/Array/fromAsync`, `language/expressions/await`, `language/expressions/async-function`, `built-ins/AsyncGeneratorFunction`, `language/statements/for-await-of`): **1,438 / 1,467 (98.0%)**.
- **Engine & broader conformance gates (after merging `origin/main` `4adc2d35`):**
  - `make test`: **646 / 646** unit suites + **114 / 114** cross-origin checks.
  - `make conformance` (**1,973 / 1,973**), `make js-conformance` (**1,153 / 1,158**, **90 / 90** everyday), `make dom-conformance` (**678 / 678**, **68 / 68** everyday), `make url-conformance` (**1,188 / 1,188**), `make wpt` (**9,570 / 9,824**, 0 unlisted failures), `make diff-trees` (**6,000 / 6,000** corrected parse5 trees), `make verify-promise-iterators` (**34 / 34**), `make verify-bytecode` (**493 / 493** agree, **17 / 17** refused), `verify_promise_subclass.py` (**22 / 22**), `verify_gc_residue.py` (**25 / 25** flat), `verify_gc_stress.py --seeds 1,2` (**31 / 31** cases, **62 / 62** runs, 875 collections), `verify_js_error_terminal.py` (**6 / 6**), `make -j2 fuzz-pages fuzz-pipeline fuzz-media fuzz-color fuzz-brotli` (0 findings), and `check_{numbers,suites,docs,rows,ci_parts}.py` (0 failures).

### Reproduce

```sh
make -j"$(nproc)" build/litebird
make test
make -j2 asan-suite SUITE=tests/suites/616-promise-conformance.cpp
python3 tools/conformance/run_test262.py --binary build/litebird built-ins/Promise
python3 tools/conformance/verify_promise_subclass.py --binary build/litebird
```
