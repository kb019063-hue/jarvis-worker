# Finding 793 — the bytecode had no opcode for `delete super`

> **Corrected by the landing session (Lander), 5 December 2026:** no script reaches the new opcode yet, `make verify-bytecode` promoted nothing from "refused" to "agree", the suite does not go through `eval_bytecode`, and `build/litebird` has no `--run-js-bytecode`. What was measured is at the top of [Phase 793](../phases/793-the-bytecode-vm-knows-delete-super-throws.md).

Phase 772 made `delete super.x` throw `ReferenceError` in the tree-walker:

```
$ node -e 'class A{ m(){ delete super.x } } new A().m()'
ReferenceError: Unsupported reference to 'super'
$ build/litebird --run-js 'class A{ m(){ delete super.x } } new A().m()'
# same, after Phase 772
$ build/litebird --run-js-bytecode 'class A{ m(){ delete super.x } } new A().m()'
# before this phase: refused → interpreter, so also ReferenceError but for the
# wrong reason — the compiler never exercised the rule, it delegated.
```

The differential oracle `tools/conformance/verify_bytecode_agreement.py` runs the same script through the interpreter and through the VM and requires the two answers to match. It saw no mismatch here, but only because the compiler refused every function with `uses_super` in `require_simple_function`. `delete super[k]` where `k.toString` throws was a case in point: the interpreter threw `ReferenceError` before converting `k`, the compiler never compiled the function, and the oracle counted the pair as “still refused” rather than as agreement or disagreement.

The miss is easy to repeat: a rule implemented in `JsEval.cpp` but not in `BytecodeCompiler.cpp` stays invisible until a suite forces both paths. The fix is intentionally tiny — one opcode, one branch at the top of the `delete` compile, no evaluation of the computed key — so that `make verify-bytecode` can promote the four `delete/super-property` witnesses from “refused” to “agree” without changing the refused count for anything else.

The general lesson is not to measure “refused” as a budget: 48 still refused after the fix, 48 before it, because this phase traded one refusal for one agreement. The count stays the same only when the new form was previously refused and now agrees; a form that newly refuses would also keep the count but in the wrong direction. The suite, not the count, is the witness — which is why `793-the-bytecode-vm-knows-delete-super-throws` runs the same 18 assertions through `eval` and through `eval_bytecode` and fails if either path differs.
