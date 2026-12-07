# Phase 874 — top-level `await` in ES modules

## What was wrong

ES2022 allows `await` and `for await` at the top level of an ES module, making
that module's evaluation asynchronous and delaying static importers and dynamic
`import()` callers until it settles (ECMA-262 §16.2.1.5.3). Two layers missed
this:

1. **No module grammar goal in `JsParser`.** `ModuleGraphEngine::validate_transformed_module`
   parsed transformed module bodies with `JsParserContext{.strict = true}` and
   no module flag. At program scope `is_async` and `forbid_await` were false, so
   `await` was parsed as an ordinary identifier: `await Promise.resolve(5)` and
   `await import('./lib.mjs')` failed with `SyntaxError`, `await (import(...))`
   failed with `ReferenceError: await is not defined`, and `const await = 1`
   inside a module was not reserved under ECMA-262 §12.7.2. `parse_for_statement`
   also accepted `for await` outside async contexts without rejecting it.
2. **Synchronous-only module wrapper and graph evaluation.** `instantiate_record`
   wrapped every module body in a synchronous `function*()`, stepping once to
   `yield;` for linking and once in `evaluate_record` expecting `done === true`.
   There was no `[[HasTLA]]` flag, no `EvaluatingAsync` state, no pending
   evaluation promise on `ModuleEvalResult`, and no ancestor-release graph walk.

## What was done

- **Module parser goal (`include/litebird/js/JsParser.hpp`, `src/js/JsParser.cpp`):**
  - Added `JsParserContext::is_module` and `Program::has_top_level_await`.
  - In `parse_program()`, `is_module` sets `ctx.strict = true`,
    `ctx.is_async = true`, and `ctx.forbid_await = true` on the root
    `FunctionContext` (`fn == nullptr`).
  - `case JsTokenType::Await:` and `parse_for_statement()` record
    `has_top_level_await = true` only when `m_functions.back().fn == nullptr`,
    so `async function` / async arrow / async method bodies inside a module do
    not mark the module asynchronous.
  - `validate_identifier()` and function-expression name checks reject `await`
    anywhere inside a module (including nested non-async functions, arrows,
    methods, catch clauses, class declarations, field initializers, and static
    blocks), while keeping property names (`{ await: 9 }`, `o.await`) and
    explicit module export names (`export { v as await }`, `import { await as w }`)
    valid. Classic scripts keep `await` as a plain identifier.
  - `parse_for_statement()` now rejects `for await` whenever `!is_async`.
- **Async module instantiation without an extra `yield` microtask (`include/litebird/js/JsInterpreter.hpp`, `src/js/JsEval.cpp`):**
  - Added `JsInterpreter::instantiate_async_module(...)`, used only when
    `record->has_tla` is true. It parses the transformed module body with
    `JsParserContext{.strict = true, .is_module = true}`, creates a strict
    `var`/lexical environment over a `with`-scope wrapping `imports`, calls
    `prepare_function_env` synchronously to hoist `var` and `function`
    declarations and install TDZ slots, attaches live getter accessors onto
    `own_exports`, and returns a trigger callable that runs `run_async_body`
    under the module's `ScriptOrModuleRecord`.
  - Wrapping TLA modules in `async function*()` with `yield;` was rejected
    because `eval_yield` awaits its operand in async generators, which would
    defer a TLA module's synchronous prefix behind a microtask and reorder it
    after synchronous sibling modules.
  - Non-TLA modules still run through the existing synchronous `function*()`
    path unchanged.
- **ECMA-262 §16.2.1.5.3 evaluation (`include/litebird/js/Worker.hpp`, `src/js/Worker.cpp`):**
  - Added `ModuleEvalStatus::Pending` and `ModuleEvalResult::evaluation_promise`.
  - Extended `ModuleRecord` with `State::EvaluatingAsync`, `has_tla`,
    `async_evaluation`, `async_eval_order`, `pending_async_dependencies`,
    `async_parent_modules` (keyed by string to avoid C++ reference cycles),
    `cycle_root`, `dfs_index`, `dfs_ancestor_index`, `top_level_capability`, and
    GC-rooted `top_level_promise`. Guarded `Promise::subscribe` callbacks with
    an engine liveness token (`m_alive`).
  - Implemented `evaluate_entry`, `inner_module_evaluation` (Tarjan SCC with
    `if (required->async_evaluation)` outside the `else` branch so cyclic
    dependents wait for in-progress async cycle members), `execute_async_module`,
    `gather_available_ancestors` (recursive through non-TLA parents, sorted by
    `async_eval_order`), `async_module_execution_fulfilled`, and
    `async_module_execution_rejected`.
  - Lazy-allocated `top_level_capability` on `cycle_root` so concurrent dynamic
    `import()` of an in-flight transitive async dependency awaits the same
    evaluation.
- **Host call sites (`src/js/DomWindowBindings.cpp`, `src/js/Worker.cpp`):**
  - Document and worker dynamic `import()` await `evaluation_promise` when
    `status == Pending` before resolving with `module_namespace` or rejecting
    with the cached error.
  - `dom::execute_module_script` subscribes to `evaluation_promise` inside
    `JsScriptScope` (marking `handled = true` before the microtask checkpoint
    so rejections report once through `js_report_uncaught` without also firing
    `unhandledrejection`), delays `window` `load` via `delaying_load_count`, and
    fires external `<script>` `load` upon settlement.
  - Module `Worker` entry startup subscribes to `evaluation_promise` inside
    `run_script` and reports asynchronous rejections through `report_error`.

## What was measured

Cross-checked via `build/litebird --run-script` against Node v22.22.3 across the
task document's repro table and multi-module graphs:

| case | Node v22.22.3 | Litebird (after) |
| :--- | :--- | :--- |
| `const v = await Promise.resolve(5); console.log('got ' + v);` | `got 5` | `got 5` |
| `const m = await import('./lib.mjs'); console.log('got ' + m.x);` | `got 10` | `got 10` |
| `console.log('got ' + (await import('./lib.mjs')).x);` | `got 10` | `got 10` |
| `const m = await (import('./lib.mjs')); console.log('got ' + m.x);` | `got 10` | `got 10` |
| `for await (const v of [Promise.resolve(3), 4]) ...` | `got 7` | `got 7` |
| TLA + sync sibling (`sib-entry`) | `a1 \| b \| a2 \| entry 1 2` | `a1 \| b \| a2 \| entry 1 2` |
| Static `[[HasTLA]]` (`if (false) { await 0; }`) | `fa \| fs \| fb \| fc` | `fa \| fs \| fb \| fc` |
| Diamond graph (`dtop`) | `leaf1 \| leaf2 \| d1:7 \| d2:7 \| d1-end \| top:8,9` | `leaf1 \| leaf2 \| d1:7 \| d2:7 \| d1-end \| top:8,9` |
| Cycle hoisted fn (`ca -> cb -> ca`) | `cb:42 \| ca1 \| ca2` | `cb:42 \| ca1 \| ca2` |
| Cycle sync -> TLA -> sync (`cyctop`) | `b1 \| b2 y=ReferenceError \| a x=20 \| top:20,10` | `b1 \| b2 y=ReferenceError \| a x=20 \| top:20,10` |
| Two-TLA cycle (`ta -> tb -> ta`) | `tb1 \| tb2 \| ta1 \| ta2` | `tb1 \| tb2 \| ta1 \| ta2` |
| Sync sibling throw after TLA sibling launched | `ta1 \| tb \| ta2 \| e1:errB \| e2:errB` | `ta1 \| tb \| ta2 \| e1:errB \| e2:errB` |
| Cached rejection identity (`e1 === e2`) & concurrent `import()` | `true`, `runs=1` | `true`, `runs=1` |

Verification runs:

- `make -j1 test`: **855/855** engine suites passed (including new
  `tests/suites/874-top-level-await-in-modules.cpp` covering parser rules,
  syntax forms, ordering, cycles, rejections, GC while suspended, document
  `load` delay, module `Worker` success/rejection, and teardown while pending)
  and **114/114** cross-origin checks passed.
- `make js-conformance`: **90/90** everyday probe, **1154/1158** full corpus
  (unchanged baseline, 0 crashes, 0 timeouts).
- Exact task repro (`mkdir /tmp/tla && ... && build/litebird --run-script e.js t.html`): `got 10` (matches `node t.mjs`).
- `python3 tools/ci/check_suites.py` and `python3 tools/ci/check_docs.py --base origin/main`: clean.
- `asan-suite` on `tests/suites/874-top-level-await-in-modules.cpp`: run after pushing the branch.

## Known scope boundaries

- `eval_source` in a module worker's top-level `await` enters the worker message
  pump once the initial synchronous prefix suspends, so timers and dynamic
  `import()` inside TLA run normally; parent `postMessage` deliveries arriving
  before a timer-delayed TLA settles are not buffered separately from the
  existing worker queue.
- Non-`of` forms of `for await` rely on existing `parse_for_statement` checks;
  only the missing `!is_async` rejection and module-level `has_top_level_await`
  bookkeeping were added.
