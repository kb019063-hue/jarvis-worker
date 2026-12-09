# Finding 958 — The bytecode VM silently fell back to globals for outer locals, and sloppy block functions never hoisted

- **Phase:** [958 — The bytecode VM refuses closures over enclosing locals, and sloppy block functions hoist](../phases/958-vm-refuses-closures-and-block-functions-hoist.md)
- **Task:** [947 — The bytecode VM throws `ReferenceError` where a function reads a `let` of the block it stands in](../tasks/947-the-bytecode-vm-throws-where-a-function-reads-a-let-of-its-block.md)
- **Date:** 2026-12-08

## Root causes

### 1. Isolated nested `BytecodeCompiler` frames (`src/js/BytecodeCompiler.cpp`)

When compiling a nested `FunctionDeclaration`, `FunctionExpression`, or arrow function, `BytecodeCompiler::emit_function_value` instantiated a fresh `BytecodeCompiler sub_compiler(sub_fn)` with no pointer to the enclosing `BytecodeCompiler`. Consequently, `sub_compiler.resolve_local(name)` only inspected the nested function's own parameters, `var_names`, and inner block slots. Any reference to an enclosing block `let`/`const`/`function`, enclosing function parameter/`var`/`let`/`function`, switch-scope lexical, or named `FunctionExpression` self-binding fell through to the global-access fallback:

- `IdentifierExpr` emitted `OpGetGlobalChecked` (throwing spurious `ReferenceError: x is not defined`, or silently reading an unrelated global `var x`) or `OpGetGlobal` for `typeof x` (silently returning `"undefined"` instead of the outer local's type).
- `AssignExpr` emitted `OpGetGlobalChecked` on compound reads and `OpSetGlobal` on stores (silently mutating globals instead of the outer local).
- `UpdateExpr` emitted `OpGetGlobalChecked` and `OpSetGlobal`.
- `compile_binding` (`JsDeclKind::Var`) emitted `OpSetGlobal` for non-declaring `for (x of ...)` assignments targeting an outer local.
- `instantiate_scope_lexicals` also compiled each hoisted `FunctionDeclStmt` before adding its own name and later siblings' names to `m_locals`, so self- and mutual-recursion inside blocks or functions was invisible during sibling compilation.

Only functions syntactically inside `catch` or `finally` (`m_catch_depth || m_finalizer_depth`) were refused. Walking the parent chain (`m_parent` -> `m_locals`, `m_pending_locals`, `m_self_expr_name`) closes all of these fallback sites cleanly without refusing non-capturing nested functions or top-level script recursion.

### 2. Missing Annex B.3.3 & B.3.4 semantics (`src/js/JsParser.cpp`, `src/js/JsEval.cpp`, `src/js/BytecodeCompiler.cpp`)

1. Block-level and switch-level `FunctionDeclaration`s were hoisted solely into the block/switch lexical environment (`exec_block`, `exec_switch`, `instantiate_scope_lexicals`), and evaluating `NodeKind::FunctionDecl` was a no-op in both `JsInterpreter::exec` and `BytecodeCompiler::compile_stmt`. In sloppy code, no outer `var` binding was initialized to `undefined` on script/function/eval entry and no runtime `SetMutableBinding` copied the block binding to the variable environment when execution reached the declaration.
2. Bare sloppy `if (cond) function f() {}` / `else function f() {}` branches were parsed directly into the enclosing `m_blocks.back()` instead of being wrapped in an implicit single-statement `BlockStmt` (Annex B.3.4). That caused untaken `if` arms to hoist eagerly as top-level functions and caused spurious duplicate-declaration `SyntaxError`s against an enclosing `let f`.

Because `Program` declarations in direct `eval` and multi-script global execution can collide at runtime with an intervening lexical environment or a global `let`/`const` (which Annex B.3.3.2 / B.3.3.3 must silently skip rather than reject with `SyntaxError`), eligible script/eval names must be stored separately (`Program::annex_b_var_names`) from `Program::var_names`, and runtime skips carried per activation on `Frame::annex_b_skipped`.

Note on V8/Node `v22.22.3` vs ECMA-262: Node diverges on two known V8 bugs (`arguments` inside a sloppy function block `function o(){ { function arguments(){} } return typeof arguments; }` and nested same-name block functions `{ function f(){return 1} { function f(){return 2} } }`). Following ECMA-262 Annex B.3.2.1 directly passes both `annexB/language/function-code/block-decl-func-skip-arguments.js` and `annexB/language/function-code/block-decl-nested-blocks-with-fun-decl.js`.

## Existing suite adjustment

`tests/suites/936-the-vm-enforces-block-and-catch-tdz.cpp:60` asserted `"undefined"` for the sloppy program `function f(){{{function g(){return 2}}return typeof g}}f()`, capturing the pre-Annex-B.3.3 behavior. Updated to assert `"function"` in sloppy mode (matching Node `v22.22.3` and ECMA-262) and added the matching strict-mode assertion expecting `"undefined"`.
