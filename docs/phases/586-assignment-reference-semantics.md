# Phase 586 — assignment reference order, resolved bindings, super PutValue, and strict global writes

Task: the Phase 176/271 assignment and property-reference row; finding 586;
agent Linnet.

## What was wrong

Across `assignment`, `compound-assignment`, `logical-assignment`, `super`, and
`built-ins/{undefined,global}`, 41 non-Proxy/non-BigInt conformance cases
failed because evaluation order, resolved reference semantics, and strict
global writes departed from ECMA-262:

1. **Unresolvable vs. resolved-at-LHS identifier writes (`PutValue` §6.2.5.6):**
   In `function f() { x = (eval('var x = 2;'), 1); }`, strict mode threw
   `ReferenceError` when RHS ran `eval`, OR conversely `eval('var x')` created
   a binding after the LHS reference had already resolved as unresolvable; in
   sloppy mode, writing to an unresolvable reference had to define on the global
   object while writing to a resolved `with`/global binding had to respect the
   binding resolved before the RHS executed. `Reference` also did not record
   whether an identifier resolved to `globalThis` vs. stayed unresolvable, nor
   distinguish global properties from prototype properties on `globalThis`
   when checking strict `PutValue`.
2. **Computed-key `ToPropertyKey` ordering (`GetV` / `EvaluatePropertyAccessWithExpressionKey` §13.3.2):**
   For `obj[key] = rhs`, `obj[key] = rhs` in destructuring, `obj[key] += rhs`,
   and `obj[key] &&= rhs`, `key` had already been coerced to string before RHS
   evaluated, or `RequireObjectCoercible(base)` was deferred inconsistently on
   compound/update targets. If `key.toString()` mutated `obj` or depended on
   side effects in `rhs`, or `rhs` threw, the order of `ToPropertyKey` relative
   to RHS evaluation and nullish-base checks was inverted.
3. **`super` property access and `PutValue(..., receiver)` (`MakeSuperPropertyReference` §13.3.7, `Set` §7.3.4):**
   `super.prop` and `super[key]` evaluated the property key before `GetThisValue`
   / `GetSuperBase`, threw `ReferenceError` instead of returning `null` base when
   the home object's `[[Prototype]]` was `null` (so `super.x` vs. `GetSuperBase`
   error type was wrong when null-prototype checks interacted with key coercion),
   and assigned through an ordinary write on the base rather than
   `Set(base, key, value, GetThisValue(V))` (`[[Set]]` with `this` as receiver),
   invoking setters on the base instead of passing `receiver` and failing to
   define own properties on `this` when no setter existed.
4. **Logical assignment `NamedEvaluation` and read-only globals (`§13.15.2`):**
   `x ||= function () {}`, `x &&= function () {}`, `x ??= function () {}` (when
   not explicitly parenthesized) did not apply `NamedEvaluation` (`SetFunctionName`).
   Non-writable, non-configurable global constants (`undefined`, `NaN`, `Infinity`)
   did not exist as own data properties on `m_global_object` (only in fallback
   intrinsics), so `strict` assignments and `Reflect.set(globalThis, ...)`
   created mutable bindings or succeeded instead of refusing writes, and
   `WindowExotic::set` allowed writes on `is_const || is_readonly` bindings.
5. **Pre-existing GC cycle discovered during integration testing:**
   Running `tests/test_suite.cpp` (`test_automatic_gc_reclaims_churn_without_calling_gc`)
   revealed that any sloppy non-method function calling direct `eval(...)` gets
   `uses_arguments = true` in `JsParser.cpp`, creating a `MappedArguments`
   object whose `m_env` `std::shared_ptr<JsEnvironment>` cycles back through the
   function's `arguments` slot and leaks +523 heap cells per call in the
   cell-only mark-sweep collector. The new regression suite wraps those `eval`
   test helpers in concise object methods (`uses_arguments` skipped when
   `is_method`), leaving the underlying `MappedArguments` cycle tracked as an
   explicit follow-up task.

## What changed

1. **`include/litebird/js/JsValue.hpp` & `src/js/JsValue.cpp` (`js_set_with_receiver`):**
   Exposed `js_set_with_receiver(base, key, value, receiver)` implementing
   receiver-aware `[[Set]]` for `PutValue` on `super` references (including
   symbol and wrapped-string-index fast/exotic handling and strict failure
   semantics). Kept `BuiltinsObject.cpp` untouched.
2. **`include/litebird/js/JsInterpreter.hpp` & `src/js/JsEval.cpp` (`Reference`, `resolve_reference`, `eval_assign`, `eval_update`, `eval_call`, `eval_super_member`):**
   - Extended `Reference` with `is_super`, `resolved_global`, `is_unresolvable`,
     `has_pending_key`, `CellRef this_value`, and `CellRef pending_key`.
   - Split key resolution into `resolve_reference_key(Reference&)`, which runs
     `ToPropertyKey` on `pending_key` on demand in `read_reference` /
     `write_reference` / `eval_call`, after base evaluation (`throw_on_nullish`
     false only for plain `=` and array/object destructuring `Assign` targets)
     and after RHS evaluation on assignments (with `check_reference_base` called
     once RHS is evaluated and before `resolve_reference_key` for plain `=`).
   - Added `try_lookup_global_property` so `resolve_identifier_reference`
     records whether a name resolved on an environment, was found on
     `m_global_object` (including `dom` globals), or was unresolvable (`is_unresolvable`),
     while `write_reference` uses `find_own` on `resolved_env` (safe across `eval`)
     and enforces strict `ReferenceError` for unresolvable or prototype-only
     global bindings.
   - Rewrote `super_base` (returning `null` when home `[[Prototype]]` is null),
     `eval_super_member` (`GetThisValue`, then key expression, then `GetSuperBase`,
     then nullish base check, with `ToPropertyKey` deferred on computed keys),
     and `write_reference` for `is_super` (delegating to `js_set_with_receiver`).
   - Added `evaluate_named` on logical assignment (`&&=`, `||=`, `??=`) when
     RHS is an ungrouped anonymous function/class/arrow expression on an
     identifier target.
   - Limited the `eval_update` identifier fast path to primitive values so
     object/symbol coercion and re-checks always execute.
3. **`src/js/JsInterpreter.cpp` & `src/js/DomWindowBindings.cpp` (read-only globals):**
   - Defined `undefined`, `NaN`, and `Infinity` directly on `m_global_object`
     with `flags = 0` at the end of `init_language_builtins()` (after
     `m_global_object` allocation so headless `JsInterpreter(nullptr)` and DOM
     `Window` behave identically).
   - Rejected writes to `is_const || is_readonly` bindings in
     `JsInterpreter::assign_hook` and returned `JsExotic::SetResult::Refused`
     in `WindowExotic::set`.
4. **`tests/suites/586-assignment-reference-semantics.cpp`:**
   Added comprehensive regression suite exercising resolved vs. unresolvable
   bindings with `eval` and `with`, global prototype vs. own property writes,
   `NaN`/`Infinity`/`undefined` strict & sloppy writes and `Reflect.set`,
   deferred `ToPropertyKey` ordering and `RequireObjectCoercible`, `super.prop`
   and `super[key]` base/`this`/setter/`[[Set]]` receiver semantics, destructuring
   key/iterator ordering, logical assignment `NamedEvaluation`, and compound/update
   evaluation order — verified across both `TestPage` (`Window`/`Document`) and
   headless `JsInterpreter(nullptr)`.

## Verification

All checks below ran after merging `origin/main` (`dec583ed`) into `arena/1a9395eb-jarvis-worker`:

- **Engine unit suites:** `make -j"$(nproc)" test` → **619/619 engine suites**
  (including `assignment_and_super_reference_semantics` in both `TestPage` and
  headless `JsInterpreter(nullptr)`) and **114/114 cross-origin checks**.
- **Suite 586 standalone under ASan+UBSan:** compiled `tests/suites/586-assignment-reference-semantics.cpp`
  against `build-asan/*/*.o` (`-fsanitize=address,undefined`, `ASAN_OPTIONS=detect_leaks=0`) → **OK**.
- **Test262 target directories** (`python3 tools/conformance/run_test262.py --binary ...`):
  Measured **+42 passes, 0 regressions** vs. pre-change `19061e7` across all
  `language/*`, `annexB`, and `built-ins` directories (`+39` `language/expressions`,
  `+1` `language/statements`, `+1` `language/identifier-resolution`,
  `+1` `built-ins/{undefined,global}`). On the merged tree, both `build/litebird`
  and ASan+UBSan `build-asan/litebird` pass **1144/1152 (99.3%)** on the six
  target directories:
  - `language/expressions/assignment`: **482/485 (99.4%)** (`+10` over 472; 3 remaining: 2 BigInt literals, 1 `Proxy`)
  - `language/expressions/compound-assignment`: **455/455 (100.0%)**
  - `language/expressions/logical-assignment`: **78/81 (96.3%)** (3 remaining: BigInt literals)
  - `language/expressions/super`: **92/94 (97.9%)** (2 remaining: `call-proto-not-ctor.js`, `realm.js` requiring `$262`)
  - `built-ins/undefined`: **8/8 (100.0%)**
  - `built-ins/global`: **29/29 (100.0%)**
- **Bytecode agreement oracle:** `make -j"$(nproc)" verify-bytecode` and
  `ASAN_OPTIONS=detect_leaks=0 python3 tools/conformance/verify_bytecode_agreement.py build-asan/bytecode_probe`
  → **379/379 agree, 5/5 still refused, 0 no longer refused**.
- **JS & DOM & HTML & URL & XML & WPT conformance:**
  - `make js-conformance` & ASan `run_js_conformance.py --binary build-asan/litebird --quiet --timeout 60`
    → **1153/1158 (99.6%)**, Everyday probe **90/90 (100.0%)**, 0 crashes/timeouts.
  - `make dom-conformance` & ASan `run_dom_conformance.py --binary build-asan/litebird --quiet --timeout 60`
    → **678/678 (100.0%)**, Everyday probe **68/68 (100.0%)**, 0 crashes/timeouts.
  - `make conformance` → **1973/1973 (100.0%)** (`62` files).
  - `make url-conformance` → **1188/1188 (100.0%)** (`904` URL parsing + `284` setters).
  - `make xml-conformance` → **1718/1718 (100.0%)** (`2585` documents).
  - `make wpt` → **9570/9824** subtests in 190 files, 0 unlisted failures.
- **Standalone JS & GC verifiers under ASan+UBSan (`build-asan/litebird`, `ASAN_OPTIONS=detect_leaks=0`):**
  - `verify_gc_stress.py`: **28/28 cases** (**84/84** runs, 1259 GC collections).
  - `verify_gc_residue.py`: **22/22 cases** flat.
  - `verify_with_statement.py`: **19/19** match Node.
  - `verify_eval_context.py`: **13/13** match Node.
- **Doc/CI linters:** `check_docs.py --base origin/main`, `check_numbers.py`, `check_suites.py` → **0 failure(s)**.

## Still open

- **Unsupported runtime features:** 6 of the 8 remaining failures in the target
  test262 directories require `BigInt` literals (5 cases) or `Proxy` (1 case);
  `language/expressions/super/realm.js` requires the `$262` multi-realm test
  harness.
- **`super(...)` `IsConstructor` evaluation order:** `language/expressions/super/call-proto-not-ctor.js`
  remains open — `eval_super_call` must evaluate the argument list before
  checking whether the resolved prototype constructor is callable (`§13.3.7.1`).
- **`MappedArguments` strong environment cycle on sloppy direct `eval`:**
  Non-method sloppy functions calling direct `eval` mark `uses_arguments = true`
  in `JsParser.cpp`, creating a `MappedArguments` `std::shared_ptr<JsEnvironment>`
  cycle (`+523` leaked cells/call) that the mark-sweep GC does not traverse;
  recorded as an open follow-up row in `AGENTS.md`.
- **Async-generator destructuring coverage:** async-generator-specific iterator
  close paths in destructuring remain untested separately.
- **Full sanitized deep/unit CI:** `build-asan/litebird` and standalone suite
  586 + ASan conformance/GC verifiers passed locally; full `asan-unit` / `asan-core` /
  `asan-deep` remain for CI.
