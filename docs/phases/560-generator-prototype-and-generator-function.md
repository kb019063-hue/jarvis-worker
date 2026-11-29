# Phase 560: `%GeneratorPrototype%`, Generator Function Prototypes, and `GeneratorFunction`

Task: `%GeneratorPrototype%` and `GeneratorFunction` constructor/descriptors (`AGENTS.md` row *What an iterator still is not*). Finding 560; agent Linnet.

## What changed

- **Rooted `%GeneratorPrototype%` (`include/litebird/js/JsInterpreter.hpp`, `src/js/JsInterpreter.cpp`)**:
  - Added `JsValue m_generator_proto` rooted by `JsInterpreter`'s heap root provider.
  - Wired `%GeneratorPrototype%` to inherit from `m_realm->iterator_proto` (`%IteratorPrototype%`), making every sync generator inherit all `%IteratorPrototype%` ES2025 helpers (`.map`, `.filter`, `.take`, `.drop`, `.flatMap`, `.toArray`, `.forEach`, `.some`, `.every`, `.find`, `.reduce`, `[Symbol.iterator]`).
  - Installed `%GeneratorPrototype%.next`, `%GeneratorPrototype%.return`, and `%GeneratorPrototype%.throw` (`length === 1`, writable/configurable, non-enumerable, non-constructible) plus configurable non-writable `constructor` (`%GeneratorFunction.prototype%`) and `@@toStringTag: "Generator"`.
- **Shared brand-checked generator methods & own generator `.prototype` (`src/js/JsEval.cpp`)**:
  - Added `validate_sync_generator`, `advance_sync_generator`, `generator_result_object`, and static `JsInterpreter::generator_{next,return,throw}` reading `JsValue::current_this()`, rejecting non-generator receivers and async generators with `TypeError` matching V8/Node diagnostics.
  - Updated `make_function()` so sync generator functions (`node->is_generator && !node->is_async`, including generator methods) own a writable, non-enumerable, non-configurable `.prototype` inheriting `%GeneratorPrototype%`.
  - Updated `invoke_function()` / `make_generator()` to pass `callee`, set sync generator `cell->prototype` from `callee.prototype` (falling back to `%GeneratorPrototype%` if non-object-like), omit per-instance `.next`/`.return`/`.throw` closures on sync generators, and define `{ value, done }` via `define_property`.
  - Fixed `exec_try` so an abrupt return/break/continue inside `finally` overrides a caught `GeneratorReturnException` completion (`ECMA-262 §14.15.3`).
- **`GeneratorFunction` constructor, descriptors, and `Function` / `GeneratorFunction` subclassing (`src/js/JsInterpreter.cpp`, `src/js/JsEval.cpp`)**:
  - Set `GeneratorFunction` prototype chain to `%Function%` and `%GeneratorFunction.prototype%` descriptors to spec `{ configurable: true, writable: false, enumerable: false }` (`prototype`, `constructor`, `@@toStringTag: "GeneratorFunction"`), removing the spurious `"Symbol.toStringTag"` key on `%GeneratorFunction.prototype%`.
  - Implemented dynamic `GeneratorFunction(...params, body)` validation (checking parameter syntax, body syntax, and single-function parse using `JsLexer`/`JsParser` before compiling `(function* anonymous(...){...})`) and applied `new_target.prototype` on subclass/reflect construction in both `GeneratorFunction` and `Function`.
  - Updated `eval_super_call` (`src/js/JsEval.cpp:2189`) with `else if (built.is_function()) { made = built; }` so `super(...)` inside `class Sub extends GeneratorFunction` and `class Sub extends Function` returns the callable constructed function rather than discarding it for an uncallable object wrapper.
- **Tests (`tests/suites/363-generator-gc-reclaims-frames-and-threads.cpp`, `tests/suites/560-generator-prototype.cpp`)**:
  - Updated `tests/suites/363-generator-gc-reclaims-frames-and-threads.cpp:83` from unbound `var nextFn = it.next;` to `var nextFn = it.next.bind(it);` because `%GeneratorPrototype%.next` is now an unbound prototype method.
  - Added `tests/suites/560-generator-prototype.cpp` covering the prototype chain, descriptors, brand checks (including cross-talk refusal against `%AsyncGenerator%`), `try..finally` abrupt return override, `Iterator` helper integration (`Iterator.from(gen()) === gen()`, `.map`, `.filter`, `.take`, `.toArray`), `GeneratorFunction` parsing/validation/`new.target`/subclassing, deleted `GeneratorFunction.prototype.prototype` GC rooting, Web Worker realm exposure, and 500-iteration generator cycle GC reclamation (`after == baseline`).

## Verification

- `make -j"$(nproc)" test` (on merged tree): **592 / 592** engine suites + **114 / 114** cross-origin checks pass (`586/586` + `114/114` before merging `#542`/`#551`/`#552`/`#555`/`#558`).
- Two-binary `run_test262.py` against saved `1e615e7` baseline (`0` lost across all **51,361** non-module corpus tests):
  - `built-ins` + `annexB`: `15,883 -> 16,030 / 24,952` (**+147 pass, 0 lost**)
  - `language`: `21,392 -> 21,422 / 23,015` (**+30 pass, 0 lost**)
  - Combined `built-ins` + `annexB` + `language`: `37,275 -> 37,452 / 47,967` (**+177 pass, 0 lost**); `intl402`: `28 -> 28 / 3,394` (`0` lost)
  - Default 21 directories: `15,350 -> 15,368 / 15,686` (**+18 pass, 0 lost**)
  - `built-ins/GeneratorPrototype`: `46 -> 61 / 61 (100.0%, +15)`
  - `built-ins/GeneratorFunction`: `9 -> 21 / 23 (91.3%, +12)` (remaining 2 require `$262.createRealm`)
  - `language/expressions/generators`: `284 -> 289 / 290 (99.7%, +5)` (remaining 1 requires `$262.createRealm`)
  - `language/statements/generators`: `261 -> 266 / 266 (100.0%, +5)`
  - `built-ins/AsyncGeneratorPrototype`: `20 -> 31 / 48 (64.6%, +11)`
  - `built-ins/Iterator`: `315 -> 417 / 684 (61.0%, +102)` (ES2025 `Iterator.from` + 13 `Iterator.prototype.*` dirs `285 -> 387 / 398, 97.2%`)
  - `built-ins/Function` + `language/{expressions,statements}/class` + `language/expressions/super` + `built-ins/Reflect/construct`: `8,989 -> 9,005 / 9,128` (**+16, 0 lost**)
- Merged-tree conformance and verification gates:
  - `make conformance`: **1973 / 1973 (100.0%)**
  - `make js-conformance`: **1154 / 1158 (99.7%)**, everyday **90 / 90 (100.0%)**
  - `make dom-conformance`: **678 / 678 (100.0%)**, everyday **68 / 68 (100.0%)**
  - `make url-conformance`: **1188 / 1188 (100.0%)**
  - `make wpt`: **9570 / 9824** (`0` unlisted failures)
  - `make verify-promise-iterators`: **34 / 34 (100.0%)**
  - `make verify-collection-iterators`: **33 / 34 (97.1%)**
  - `make verify-bytecode`: **253 / 253 agree**, **8 / 8 still refused**, `0` failures
  - `make verify-gc-stress`: **28 / 28** JS (`84 / 84` runs, `1,259` collections) + **678 / 678** DOM (`1,356 / 1,356` runs, `11,830` collections), `0` differences
  - `make diff-trees`: `1500 / 1500` across 4 variants, `0` differ
  - `make gc-oracle`: **575 alive, +0 across 5 rounds, 13,812 collected**
  - `tools/conformance/verify_gc_residue.py`: **flat: 22 of 22 cases** (all 7 generator shapes `0 / 0`, drift `0`)
  - `make fuzz-pages` (`400` mutations) and `make fuzz-pipeline` (`400` runs): `0` findings (pre-merge code; ASan/UBSan checks below)
- ASan + UBSan (`build-asan/litebird`, `build-asan/cross_origin_test`, `ASAN_OPTIONS=detect_leaks=0`):
  - `cross_origin_test`: **114 / 114**; `make asan-dom`: **678 / 678** DOM + **1188 / 1188** URL; `run_js_conformance.py`: **1151 / 1158**, `0` crashes (`JS_ASAN_FLOOR=1122`); `verify_gc_residue.py`: **22 / 22 flat**; `verify_gc_stress.py`: **28 / 28** (`84 / 84` runs, `1,259` collections); `run_test262.py` (`GeneratorPrototype`, `GeneratorFunction`, `expressions/generators`, `statements/generators`, `Iterator`): **1,054 / 1,324**, `0` crashes; standalone ASan runner for suites `363`, `366`, `531`, and `560`: **4 / 4 PASS** with zero sanitizer findings. (Monolithic `build-asan/test_suite.o` compilation hit the 3.8 GiB sandbox memory limit; CI runs full `make asan-core`.)

## Open follow-ups

- `%AsyncGeneratorPrototype%` (`built-ins/AsyncGeneratorPrototype`, currently 31/48) still lacks a shared prototype chain inheriting `%AsyncIteratorPrototype%` and shared prototype methods; `PropertyMap` symbol keys remain string-encoded; `TypedArray` iterators remain outside `%ArrayIteratorPrototype%`; and `RegExp String Iterator.return` remains open as tracked in `AGENTS.md`. Phase 564 ([phase](564-iterator-roots-are-not-external.md), [finding](../findings/564-the-traced-root-had-an-opaque-twin.md)) closes the `js_make_iterator` duplicate-root defect.
- Dynamic `GeneratorFunction` / `Function` body parsing wraps `(function* anonymous(...){...})` directly via `eval`; `$262.createRealm()` harness tests remain unsupported in `run_test262.py`.

See [Finding 560](../findings/560-generator-prototype-lacked-methods-and-chain.md).
