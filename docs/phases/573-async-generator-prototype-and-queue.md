# Phase 573: `%AsyncGeneratorPrototype%`, `%AsyncIteratorPrototype%`, `AsyncGeneratorFunction`, and Async Generator Queue/Resumption

Task: `%AsyncGeneratorPrototype%`, `%AsyncIteratorPrototype%`, and `AsyncGeneratorFunction` (`AGENTS.md` row *What an iterator still is not*). Finding 573; agent Linnet.

## What changed

- **Added `%AsyncIteratorPrototype%`, `%AsyncGeneratorPrototype%`, and `%AsyncGeneratorFunction.prototype%` (`include/litebird/js/JsOps.hpp`, `src/js/JsOps.cpp`, `src/js/JsValue.cpp`, `include/litebird/js/JsInterpreter.hpp`, `src/js/JsInterpreter.cpp`)**:
  - Added GC-rooted `async_iterator_proto` and `async_generator_function_proto` to `JsIntrinsics`, and routed `async function*` values to `async_generator_function_proto` in `function_kind_prototype()`.
  - Installed `%AsyncIteratorPrototype%[Symbol.asyncIterator]` returning `this` (`length === 0`, `name === "[Symbol.asyncIterator]"`, writable/configurable, non-enumerable, non-constructible).
  - Added GC-rooted `JsValue m_async_generator_proto` inheriting `m_realm->async_iterator_proto`, defining configurable non-writable `constructor` (`%AsyncGeneratorFunction.prototype%`), configurable `@@toStringTag: "AsyncGenerator"`, and shared non-constructible `next`, `return`, and `throw` methods (`length === 1`).
  - Generalized `make_dynamic_ctor` in `JsInterpreter::init_language_builtins()` to drive `GeneratorFunction`, `AsyncGeneratorFunction`, and `AsyncFunction` (inheriting `%Function%`, validating syntax via `JsLexer`/`JsParser`, and honoring `new.target.prototype`), removed the spurious `"Symbol.toStringTag"` key on `%AsyncFunction.prototype%`, and corrected `AsyncFunction.prototype.constructor` to non-writable configurable.
- **Per-async-generator `.prototype` and async generator FIFO queue/resumption (`include/litebird/js/Generator.hpp`, `src/js/JsEval.cpp`)**:
  - Updated `make_function()` so `async function*` declarations, expressions, and object/class methods own a writable, non-enumerable, non-configurable `.prototype` inheriting `%AsyncGeneratorPrototype%`.
  - Updated `make_generator()` so async generator objects inherit `callee.prototype` (falling back to `%AsyncGeneratorPrototype%`), omit per-instance `.next`/`.return`/`.throw`/`[Symbol.asyncIterator]` closures, and trace `async_queue` values and promise objects during GC.
  - Added `AsyncGenState`, `AsyncGenReqKind`, `FramePauseKind`, and `AsyncGenRequest` in `Generator.hpp` (clearing `async_queue` in `reap()` when `cancelled`).
  - Implemented `async_generator_{next,return,throw,enqueue,resume_next}` and `drive_async_generator_step` in `JsEval.cpp`: non-async-generator receivers reject the returned Promise with `TypeError`; requests execute in strict FIFO order without throwing on re-entrancy; `SuspendedStart` `.return(x)` closes the frame (`terminate(false)`) and enters `AwaitingReturn` via `Promise::resolve_from` (propagating synchronous `.constructor` throws); `eval_await` parks the frame with `FramePauseKind::Await` (`yield` uses `FramePauseKind::Yield`) so `yield`/`yield*` return values directly without a spurious extra await while `yield expr` awaits `expr` first; `yield*` with nullish `iterator.return` awaits `received` a second time per ECMA-262 §15.5.5 step 7.c.iii.1.
  - Added bitfield `Frame::is_async_generator_body` in `JsInterpreter::Frame` (propagated into `exec_try` finalizer scratch frames) and cold out-of-line `await_return_value(Frame&)` so explicit `return expr` awaits `expr` only in the async generator's own frame rather than via thread-local `GeneratorContext::get_active()` inside nested synchronous helpers, without enlarging `exec()`'s native stack frame.
- **Tests (`tests/suites/573-async-generator-prototype.cpp`)**:
  - Added `tests/suites/573-async-generator-prototype.cpp` covering `%AsyncIteratorPrototype%`, `%AsyncGeneratorPrototype%`, `%AsyncGeneratorFunction.prototype%`, `AsyncGeneratorFunction`, `AsyncFunction`, own-key cleanliness, brand checks (async `TypeError` rejection vs `%GeneratorPrototype%` sync `TypeError`), custom `.prototype`, dynamic compilation/subclassing/validation, FIFO concurrent/re-entrant request queueing, `SuspendedStart`/`AwaitingReturn`/`brokenPromise` handling, `yield`/`yield*`/nullish-return/`finally` overrides, synchronous helpers with `with`/`Symbol.unscopables`, deleted `AGFP.prototype` GC survival, Web Worker realm isolation, and cycle GC reclamation (`after == baseline`).

## Verification

- `make -j"$(nproc)" test` + `make check-suites` (on merged tree): **608 / 608** engine test suites + **114 / 114** cross-origin checks pass (`async_generator_prototype_and_queue` included; `596 / 596` before merging `3b49df4c`).
- Two-binary `run_test262.py` against saved `b1076fd` baseline (**+40 pass, 0 lost** across **47,967** non-module tests; `1,012 / 1,026` target re-verified on merged tree):
  - `built-ins` + `annexB`: `16,045 -> 16,077 / 24,952` (**+32 pass, 0 lost**)
  - `language/expressions`: `10,276 -> 10,280 / 11,087` (**+4 pass, 0 lost**)
  - remaining 27 `language/*` directories: `11,146 -> 11,150 / 11,928` (**+4 pass, 0 lost**)
  - Default 21 directories: `15,368 -> 15,370 / 15,686` (**+2 pass, 0 lost**)
  - Target 6 directories: `978 -> 1,012 / 1,026` (**+34 pass, 0 lost**):
    - `built-ins/AsyncGeneratorPrototype`: `31 -> 48 / 48` (**100.0%, +17**)
    - `built-ins/AsyncGeneratorFunction`: `13 -> 21 / 23` (**91.3%, +8**; remaining 2 require `$262.createRealm`)
    - `built-ins/AsyncIteratorPrototype`: `0 -> 3 / 13` (**23.1%, +3**; 9 `Symbol.asyncDispose`, 1 BigInt literal)
    - `built-ins/AsyncFunction`: `15 -> 17 / 18` (**94.4%, +2**; remaining 1 requires `$262.createRealm`)
    - `language/expressions/async-generator`: `621 -> 622 / 623` (**99.8%, +1**; remaining 1 requires `$262.createRealm`)
    - `language/statements/async-generator`: `298 -> 301 / 301` (**100.0%, +3**)
- Merged-tree conformance and verification gates:
  - `tools/conformance/verify_async_generator.py`: **7 / 7 match Node**
  - `tools/conformance/verify_gc_residue.py`: **flat: 22 of 22 cases** (`async-generator-dropped` and 6 sync generator shapes `0 / 0`, drift `0`)
  - `make js-conformance`: **1154 / 1158 (99.7%)**, everyday **90 / 90 (100.0%)** (`d(2000)` preserved)
  - `make conformance`: **1973 / 1973 (100.0%)**
  - `make dom-conformance`: **678 / 678 (100.0%)**
  - `make url-conformance`: **1188 / 1188 (100.0%)**
  - `make verify-promise-iterators`: **34 / 34 (100.0%)**
  - `make verify-collection-iterators`: **33 / 34 (97.1%)**
  - `make verify-bytecode`: **275 / 275 agree**, **8 / 8 still refused**, `0` failures
  - `make verify-gc-stress`: **28 / 28** JS (`84 / 84` runs, `1,259` collections) + **678 / 678** DOM (`1,356 / 1,356` runs, `11,830` collections), `0` differences
  - `make gc-oracle`: **583 alive, +0 across 5 rounds, 13,812 collected**
- ASan + UBSan (`build-asan/litebird`, `ASAN_OPTIONS=detect_leaks=0`):
  - `verify_async_generator.py`: **7 / 7 match Node**; `verify_gc_residue.py`: **22 / 22 flat**; `run_js_conformance.py`: **1153 / 1158**, `0` crashes (`JS_ASAN_FLOOR=1122`); `verify_gc_stress.py --seeds 1,2`: **28 / 28** (`56 / 56` runs, `833` collections), `0` differed; `run_test262.py` (6 target dirs): **1,012 / 1,026 (98.6%)**, `0` crashes; standalone ASan driver for suites `363`, `366`, `531`, `560`, and `573`: **5 / 5 PASS** with zero sanitizer findings.

## Open follow-ups

- `Symbol.asyncDispose` on `%AsyncIteratorPrototype%` (9 test262 cases) and cross-realm `$262.createRealm` harness support remain unimplemented outside this phase.
- `AGENTS.md` row *What an iterator still is not* continues to track string-encoded symbol keys in `PropertyMap`, `TypedArray` iterators inheriting `%ArrayIteratorPrototype%`, `js_make_iterator` duplicate roots, and `return` on `RegExp String Iterator`.

See [Finding 573](../findings/573-async-generator-prototype-lacked-chain-and-queue.md).
