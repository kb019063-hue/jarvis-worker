# Phase 958 — The bytecode VM refuses closures over enclosing locals, and sloppy block functions hoist (Annex B.3.3 / B.3.4)

- **Finding:** [958 — The VM fell back to globals for outer locals, and sloppy block functions never hoisted](../findings/958-vm-fell-back-to-globals-and-block-functions-never-hoisted.md)
- **Task:** [947 — The bytecode VM throws `ReferenceError` where a function reads a `let` of the block it stands in](../tasks/947-the-bytecode-vm-throws-where-a-function-reads-a-let-of-its-block.md) (row 86)
- **Suite:** `tests/suites/958-vm-refuses-closures-and-block-functions-hoist.cpp`
- **Pull request:** `#958`
- **Date:** 2026-12-08

## What changed

### 1. Bytecode compiler closure refusal (`include/litebird/js/BytecodeCompiler.hpp`, `src/js/BytecodeCompiler.cpp`)

The bytecode VM has no closure cells and documents that it refuses functions it cannot compile. Previously, `BytecodeCompiler::emit_function_value` created an isolated `sub_compiler` with no link to its enclosing compiler, so any free identifier matching an outer local missed `resolve_local` and silently emitted `OpGetGlobal`, `OpGetGlobalChecked`, or `OpSetGlobal`.

- Added `m_parent` (`const BytecodeCompiler*`), `m_self_expr_name` (`std::string`), and `m_pending_locals` (`std::vector<std::string>`) to `BytecodeCompiler`.
- Linked `sub_compiler.m_parent = this` in `emit_function_value` and set `m_self_expr_name` when compiling a named `FunctionExpr`.
- Pre-populated `m_pending_locals` in `instantiate_scope_lexicals` with all sibling `FunctionDeclStmt` names before compiling each function body so self- and mutual-recursion inside blocks and functions is caught as capturing an enclosing local (while top-level script recursion keeps using globals and compiling on the VM).
- Added `reject_enclosing_local(name)` and called it at every global-fallback path when `resolve_local(name) == -1`: `IdentifierExpr` (including `typeof` via `quiet_unresolvable`), `AssignExpr` (compound read and store), `UpdateExpr` (load and store), and `compile_binding` (`JsDeclKind::Var`, covering non-declaring `for (x of ...)`).
- Refusals throw `"Closures over enclosing local bindings are not supported by the bytecode compiler"` or `"Named function expression self-references are not supported by the bytecode compiler"`, matching `verify_bytecode_agreement.py`'s `is_refusal()` marker. Non-capturing nested functions (shadowed by a parameter, `var`, or inner lexical, or referencing only script globals) continue to compile and run on the VM.

### 2. Sloppy block-level function declarations — ECMA-262 Annex B.3.3 & B.3.4 (`include/litebird/js/JsParser.hpp`, `src/js/JsParser.cpp`, `include/litebird/js/JsInterpreter.hpp`, `src/js/JsEval.cpp`, `src/js/BytecodeCompiler.cpp`)

- **Annex B.3.4 (`JsParser::parse_single_statement_body`):** Wrapped a bare sloppy-mode plain `FunctionDeclaration` in an `if` / `else` single-statement arm inside an implicit single-statement `BlockStmt` with its own scope check, matching ECMA-262 Annex B.3.4 (`{ FunctionDeclaration }`).
- **Static eligibility pass (`collect_annex_b_stmt` / `_for_program` / `_for_function` in `src/js/JsParser.cpp`):** After parsing a sloppy script/eval `Program` (non-module) or sloppy `FunctionNode` body, walks nested `BlockStmt` and `SwitchStmt` scopes (without crossing into nested functions). Marks plain `!is_async && !is_generator` `FunctionDeclStmt`s with `annex_b_hoist = true` when replacing them with `var F` would produce no early error against enclosing `let`/`const`/`class`, enclosing block/switch function declarations, `for`/`for-in`/`for-of` lexical heads, or destructuring `catch` parameters (simple identifier `catch (e)` does not block per Annex B.3.5; same-scope duplicate plain functions share one binding per Annex B.3.3.4). For functions (Annex B.3.3.1), also blocks formal parameter `BoundNames` and `"arguments"` when `argumentsObjectNeeded` holds (§10.2.11 step 22.f), appending eligible names to `FunctionNode::var_names`. For programs, appends eligible names to `Program::annex_b_var_names` (kept separate from `var_names` so runtime lexical collisions skip hoisting instead of throwing `SyntaxError`).
- **Interpreter instantiation & runtime update (`src/js/JsEval.cpp`):**
  - In `run_program`, for sloppy scripts and sloppy direct/indirect `eval`, skips any name in `annex_b_var_names` blocked by an intervening non-simple-catch lexical scope (for eval) or a global lexical binding (or missing property on a non-extensible global object), recording skipped names on `Frame::annex_b_skipped`. Otherwise creates an uninitialized-to-`undefined` variable binding only if not already declared (`CreateGlobalVarBinding` semantics: non-configurable for scripts, configurable/`is_deletable` for eval, preserving existing global properties' values and descriptors such as `enumerable: false`).
  - In `exec` (`case NodeKind::FunctionDecl:`), when `decl->annex_b_hoist` is true, calls `exec_annex_b_function_decl`, which reads the current value of the block/switch lexical binding `env->find_own(name)` and writes it directly to `env->var_scope()` (bypassing `with` and `catch` scopes, calling `set_property` on the global object for global var scope) without altering statement completion.
- **Bytecode VM agreement (`src/js/BytecodeCompiler.cpp`):**
  - Appends `script->annex_b_var_names` to `BytecodeFunction::global_vars` (initialized to `undefined` via `try_emplace` in `VM.cpp` before execution).
  - For a hoisted `FunctionDeclStmt` with `annex_b_hoist == true`, reads the block/switch local slot and stores it to `resolve_var_local(name)` (depth 0) in functions or `OpSetGlobal` in scripts, leaving `m_completion_slot` untouched.

### 3. Oracle & test suite

- Added 20 agreeing cases (including row 86 case 6, Annex B.3.3/B.3.4 forms, and shadowed/top-level recursion) and 18 refusal cases (including all 5 row 86 closure cases verbatim plus sibling capture forms) to `tools/conformance/verify_bytecode_agreement.py`.
- Added `tests/suites/958-vm-refuses-closures-and-block-functions-hoist.cpp`.
- Updated line 60 of `tests/suites/936-the-vm-enforces-block-and-catch-tdz.cpp`, which previously asserted `"undefined"` for the sloppy program `function f(){{{function g(){return 2}}return typeof g}}f()`, to assert `"function"` (matching Node v22.22.3 and Annex B.3.3) alongside a strict-mode check asserting `"undefined"`.

## Verification

- `make verify-bytecode`:
  - `bytecode_super_test`: 5 parsed method bodies compiled and executed; 2 negative controls refused.
  - `test_bytecode_probe`: all protocol, typed-completion, numeric-sign, payload, and refusal gates passed.
  - `verify_bytecode_agreement`: `950/950` agree (`930 → 950`), `31/31` still refused (`13 → 31`), `0` no longer refused, `0` failures.
- Paired `test262` (`2e58f87d8350`, clean `main` `5ada25f` baseline `/tmp/litebird-main` vs `build/litebird`):
  - `annexB/language/{global-code,function-code,eval-code,statements}`: `377 → 775 / 803` (`46.9% → 96.5%`, **`+398` mended, `0` lost**). All 28 remaining failures are 27 `$262`-harness tests (`$262 is not defined`) and 1 unrelated `annexB/language/statements/for-in/nonstrict-initializer.js`.
  - Broad 18-directory sweep (`annexB`, `language/{global-code,function-code,eval-code,block-scope}`, `language/statements/{block,if,switch,try,labeled,function,for,for-in,for-of,with,variable,let,const}`): `3924 → 4322 / 4601` (`85.3% → 93.9%`, **`+398` mended, `0` lost**, `8` modules skipped).
- `./build/test_suite`: `914/914` passed (including `958`, `936`, and `953`).
- `make js-conformance`: `1154/1158` (`99.7%`, everyday `90/90`, `0` crashes, `0` timeouts; unchanged from `main`).
- Differential probe against Node `v22.22.3` confirmed all 6 row-86 programs: the 5 closure programs return `1, 2, 3, 3, 7` in AST (matching Node) and refuse cleanly in VM; case 6 (`{ function g() { return 1; } } typeof g`) returns `"function"` in Node, AST, and VM.
