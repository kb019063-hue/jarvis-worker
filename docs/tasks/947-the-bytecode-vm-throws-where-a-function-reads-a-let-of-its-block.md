# The bytecode VM throws `ReferenceError` where a function reads a `let` of the block it stands in

Measured on 8 December 2026 by the landing session, with
`tools/conformance/verify_bytecode_agreement.py`'s own `run_probe` on
`build/bytecode_probe`, Node 22's `vm.runInNewContext` as the second
implementation, on `main` at `d0c8f7a` and on `main` with Phase 936 (which
gives the VM the temporal dead zone of a block, a function body, a `for`
head and a `catch`: of 94 programs about it the VM answered 57 as Node does
before it and 67 with it, refused 25 and 21, and lost none).

Six programs are answered by the VM, not refused, and answered otherwise
than Node and than this engine's own interpreter, before Phase 936 and with
it:

| the program | Node and the interpreter | the VM |
| :--- | :--- | :--- |
| `{ function f() { return x; } let x = 1; f() }` | `1` | throws `ReferenceError` |
| `{ var f = function () { return x; }; let x = 2; f() }` | `2` | throws `ReferenceError` |
| `{ let f = () => x; let x = 3; f() }` | `3` | throws `ReferenceError` |
| `{ let x = 1; var f = () => { x++; return x; }; f(); f() }` | `3` | throws `ReferenceError` |
| `function f() { let x = 1; function g() { return x; } x = 7; return g(); } f()` | `7` | throws `ReferenceError` |
| `{ function g() { return 1; } } typeof g` | Node `function`; the interpreter `undefined` | `undefined` |

The first five are one thing: a function that reads, when it is called, a
`let` of the block or the function it was made in. The row of the VM says
it has no closures and refuses what it cannot do; these it does not refuse.
`make verify-bytecode` passes (0 failures), so its corpus has none of them.
The sixth is the interpreter's as well: a function declared in a block is
not seen after the block in sloppy code, where Node sees it.

The VM is not what runs a page; the interpreter is, and it answers all of
the first five as Node does.

**Status:** Done in Phase 958 ([phase](../phases/958-vm-refuses-closures-and-block-functions-hoist.md), [finding](../findings/958-vm-fell-back-to-globals-and-block-functions-never-hoisted.md), PR #958). `BytecodeCompiler` now links nested `sub_compiler` frames via `m_parent`, tracks pending sibling hoisted function names (`m_pending_locals`) and named `FunctionExpression` self-bindings (`m_self_expr_name`), and refuses closure captures cleanly across `IdentifierExpr` (including `typeof`), `AssignExpr`, `UpdateExpr`, and non-declaring `for-of` `compile_binding` fallbacks instead of emitting global opcodes. Sloppy block, `switch`, and single-statement `if`/`else` plain `FunctionDeclaration`s now implement ECMA-262 Annex B.3.3 and B.3.4 in both the AST interpreter (global, function, direct eval, and indirect eval) and the bytecode VM. All six cases (plus 32 additional closure and Annex B cases) are now in `tools/conformance/verify_bytecode_agreement.py` (`950/950` agree, `31/31` refused), `tests/suites/958-vm-refuses-closures-and-block-functions-hoist.cpp` covers both halves, and paired `test262` (`2e58f87d8350`) moved `annexB/language/{global-code,function-code,eval-code,statements}` from `377` to `775` of `803` (`+398` mended, `0` lost; all 28 remaining are 27 `$262` harness tests and 1 unrelated `for-in` initializer test).
