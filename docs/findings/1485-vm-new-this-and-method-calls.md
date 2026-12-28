# Finding 1485: the bytecode VM lacked `new`, `new.target`, receiver-bound `this`, per-evaluation function objects, and global-object resolution

**Phase:** [1485](../phases/1485-vm-new-this-and-method-calls.md)
**Task:** `docs/tasks/the-bytecode-vm-has-a-differential-oracle-since-phase-259.md`

## What was wrong

1. **`new` and `new.target` were unimplemented**: `NewExpr` compiled to `OpCall` instead of `[[Construct]]`, `uses_new_target` functions were refused, `NewTargetExpr` threw unsupported, and `js_is_constructor`, `js_construct`, `eval_super_call`, `property_cell`, `prototype` synthesis, and `to_string` checked `fd->node` without `fd->bytecode_fn` — causing `new F()`, `Reflect.construct(F, [1], G)`, and arrow `new a()` to either call as plain functions or reject constructors.
2. **Every call dropped its receiver and shared a single `this` global**: `OpCall` dropped `o` in `o.m()` and `o.t\`...\``, `VM::call_compiled` mutated `m_globals["this"]` globally instead of binding per-frame `this` (no strict `undefined`, no sloppy global fallback or primitive boxing, and no lexical `this`/`%new.target` upvalue slots for arrow functions), and `eval_tagged_template` in `JsEval.cpp` omitted `IndexExpr` receivers (`o['t']\`...\``).
3. **Closure objects shared template state and omitted metadata**: `BytecodeCompiler::emit_function_value` emitted `OpConstant` for capture-free functions (causing `g() === g()` to share one object and `fd.realm` to leak across constant templates), skipped `VarDeclStmt` `decl_hint` and `length`/`name`/sloppy `arguments`/`caller`/`prototype` setup, and compiled trailing `ExprStmt` inside functions as an implicit return value (`function f(){ 42; }` returned `42` instead of `undefined`).
4. **VM globals bypassed `Window` / `globalThis` and `let` shadowing**: `VM` did not see properties/getters on `m_global_object`, `m_global_object`'s `lookup_fallback`/`assign_hook` did not read or write `m_vm.globals()` while running, stale `VM::init_builtins()` `window`/`document` entries survived into `eval_bytecode`, and top-level `global_vars`/`global_lexicals` collided with `Window` properties such as `length` and `closed`.

## What changed

Added `OpCallMethod` and `OpConstruct`, per-frame `this`/`%new.target` local slots (forwarded via upvalues into arrow functions), unconditional `OpClosure` allocation from pure chunk templates, `BytecodeFunction` metadata and `fd->bytecode_fn` integration across `JsOps`/`JsValue`/`JsEval`, function implicit-`undefined` return alignment, and `VM::m_global_object` / `global_lexicals` synchronization with `JsInterpreter` and `m_global_object`'s hooks.

## Differential result

- `make -j2 verify-bytecode`: **`1172/1172` agree, `6/6` still refused**, `0` failures.
- `tests/suites/1485-vm-new-this-and-method-calls.cpp` passes on the release build and when linked standalone against `build-asan` (`-fsanitize=address,undefined` with leak detection) (`0` extra cells across 1,500 constructor/closure churn iterations).
- `make -j2 test` (`1287` unit suites + `114` cross-origin checks), `make -j2 js-conformance` (`1202/1203`), `make dom-conformance` (`678/678`), `make url-conformance` (`1188/1188`), `make conformance` (`1973/1973`), `make wpt` (`12082/12630`, `0` unlisted), `make verify-gc-stress` (`31/31` JS, `678/678` DOM), `make gc-oracle`, `make verify-bytecode-terminal-safety` (`10/10`), `make verify-js-error-terminal-safety` (`6/6`), `make verify-promise-iterators` (`34/34`), and `make verify-collection-iterators` (`34/34`) pass (with `verify-bytecode`, JS conformance, terminal safety, and iterator verifiers also passing under `build-asan`).

## Remaining pre-existing VM gaps noted

Left outside this phase's scope:
- Strict global writes to read-only environment bindings (`'use strict'; undefined = 1`) still write to `m_globals` rather than throwing `TypeError` in `OpSetGlobal`.
- `eval_call`/`eval_new` include identifier names in non-callable/non-constructor `TypeError` messages whereas `OpCall`/`OpCallMethod`/`OpConstruct` throw value-based/generic diagnostics.
- Direct `delete`, `in`, `instanceof`, `void` (`727`), `for...in`, `super` method compilation, `async`/generators, non-simple parameters, and `arguments` remain outside this slice.
