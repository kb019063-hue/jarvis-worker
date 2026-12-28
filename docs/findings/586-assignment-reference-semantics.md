# Finding 586 — assignment references conflated global prototypes, resolved bindings, deferred ToPropertyKey, and super PutValue receiver

Phase 586; agent Linnet.

## What was wrong

Six interlocking spec bugs hid inside assignment, update, and `super`
evaluation (`src/js/JsEval.cpp`, `src/js/JsInterpreter.cpp`,
`src/js/DomWindowBindings.cpp`, and `include/litebird/js/JsInterpreter.hpp`):

1. **Global prototype vs. own property vs. unresolvable identifier:**
   `resolve_identifier_reference` did not record whether an identifier
   resolved on `m_global_object` itself vs. its prototype chain or stayed
   unresolvable (`is_unresolvable`), and `write_reference` fell back to scope
   lookup after RHS evaluation. Strict writes to prototype-only or
   initially-unresolvable bindings (when RHS `eval` injected a `var`) wrote or
   threw wrongly, and sloppy writes to resolved `with`/global bindings needed to
   use the already-resolved reference without re-resolving or letting RHS
   `eval` redirect the destination.
2. **Eager `ToPropertyKey` on computed targets:**
   `resolve_reference` coerced computed keys to string eagerly before the
   RHS ran, violating ECMA-262 §13.15.2 / §13.3.2 where the key expression is
   evaluated during LHS reference creation, `rhs` runs, `check_reference_base`
   checks nullish bases (deferred for plain `=`), and `ToPropertyKey` runs inside
   `PutValue`/`GetValue` (`read_reference` / `write_reference` / `eval_call`).
3. **`super` property base and receiver `[[Set]]`:**
   `super_base` raised `ReferenceError` immediately on null prototypes instead
   of returning `null`, `eval_super_member` evaluated the computed key before
   `GetSuperBase`, and `write_reference` ignored `this_value` instead of calling
   `[[Set]](base, key, value, receiver)` (`js_set_with_receiver`).
4. **Logical assignment `NamedEvaluation` and non-writable globals:**
   `&&=`, `||=`, `??=` skipped `NamedEvaluation` for unparenthesized anonymous
   RHS functions/classes; `undefined`, `NaN`, and `Infinity` were missing as
   own `flags = 0` properties on `m_global_object` (especially on headless
   `JsInterpreter(nullptr)` where allocation order mattered); `assign_hook` and
   `WindowExotic::set` did not reject `is_const || is_readonly` properties.
5. **`eval_update` identifier fast path:**
   Fast-pathing non-primitive identifier updates bypassed numeric coercion and
   binding re-validation edge cases.
6. **Pre-existing `MappedArguments` retention cycle:**
   Any sloppy non-method function calling direct `eval` has `uses_arguments = true`
   set by `JsParser.cpp`, creating a `MappedArguments` `std::shared_ptr<JsEnvironment>`
   cycle back through the scope's `arguments` property (`+523` leaked cells/call
   under `tests/test_suite.cpp` automatic GC verification).

## What changed

- Added `js_set_with_receiver` in `include/litebird/js/JsValue.hpp` and
  `src/js/JsValue.cpp` for `super` `PutValue` semantics without modifying
  `BuiltinsObject.cpp`.
- Extended `Reference` (`is_super`, `resolved_global`, `is_unresolvable`,
  `has_pending_key`, `this_value`, `pending_key`), added `try_lookup_global_property`
  and `resolve_reference_key`, tracked `resolved_env` using `find_own`, added
  `evaluate_named` to logical assignment, restricted `eval_update`'s identifier
  fast path to primitives, and fixed `super_base`/`eval_super_member`/`write_reference`
  in `include/litebird/js/JsInterpreter.hpp` and `src/js/JsEval.cpp`.
- Mirrored `undefined`, `NaN`, and `Infinity` onto `m_global_object` at the end
  of `JsInterpreter::init_language_builtins()`, and rejected writes to
  `is_const || is_readonly` in `JsInterpreter::assign_hook` and
  `WindowExotic::set`.
- Added `tests/suites/586-assignment-reference-semantics.cpp` covering both
  `TestPage` and headless `JsInterpreter(nullptr)`.

## Verification

- `make -j"$(nproc)" test` → **619/619 engine suites** and **114/114
  cross-origin checks** on merged `origin/main` (`dec583ed`).
- Suite 586 compiled against `build-asan/*/*.o` (`-fsanitize=address,undefined`,
  `ASAN_OPTIONS=detect_leaks=0`) → **OK**.
- Differential test262 vs. `19061e7`: **+42 passes, 0 regressions** (`language/*`,
  `annexB`, `built-ins`); post-merge target dirs pass **1144/1152 (99.3%)**
  on both `build/litebird` and `build-asan/litebird` (`assignment` 482/485,
  `compound-assignment` 455/455, `logical-assignment` 78/81, `super` 92/94,
  `built-ins/undefined` 8/8, `built-ins/global` 29/29).
- `make verify-bytecode` and ASan `verify_bytecode_agreement.py build-asan/bytecode_probe`
  → **379/379 agree, 5/5 refused**.
- ASan+UBSan (`build-asan/litebird`, `ASAN_OPTIONS=detect_leaks=0`): JS
  **1153/1158 (99.6%)**, DOM **678/678 (100.0%)**, `verify_gc_stress.py`
  **28/28 (84/84 runs, 1259 collections)**, `verify_gc_residue.py` **22/22**,
  `verify_with_statement.py` **19/19**, `verify_eval_context.py` **13/13**.
- Plain `build/litebird`: `make conformance` **1973/1973**, `make url-conformance`
  **1188/1188**, `make xml-conformance` **1718/1718**, `make wpt` **9570/9824**
  (0 unlisted failures), `check_docs.py`/`check_numbers.py`/`check_suites.py`
  **0 failure(s)**.

## Still open

- `language/expressions/super/call-proto-not-ctor.js` (`super(...)` must
  evaluate arguments before checking `IsConstructor`).
- Pre-existing `MappedArguments` `std::shared_ptr<JsEnvironment>` retention cycle
  in sloppy non-method functions calling direct `eval` (+523 cells/call).
- 6 `BigInt`/`Proxy` tests and 1 `$262` realm test in the target test262
  directories, plus async-generator destructuring coverage.
- Full CI sanitizer matrix (`asan-unit`, `asan-core`, `asan-deep`).
