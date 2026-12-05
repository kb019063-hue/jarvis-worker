# Phase 815 — `delete super` evaluates its computed key expression

Task: [the super-property deletion task](../tasks/772-a-delete-of-a-super-property-is-a-reference-error.md). Finding: [815](../findings/815-delete-super-skipped-the-computed-expression.md).

Phases 772 and 793 conflated evaluation of a computed expression with conversion of its result to a property key. Before this change the tree-walker and compiler skipped the expression completely. Node 22.22.3 instead increments a side effect and propagates an exception in that expression before rejecting the deletion; it does not call `toString` on the resulting object and does not check a null super base.

`JsInterpreter::eval_unary` now evaluates a computed `SuperMember` expression once before throwing `ReferenceError`, without converting its result. The bytecode compiler emits the expression and a pop before `OpDeleteSuper`; unsupported key expressions still refuse compilation. Uncomputed super deletion and ordinary delete are unchanged.

`tests/suites/815-delete-super-evaluates-the-computed-key.cpp` checks side effects, abrupt completion, skipped conversion, null base, object and static methods, and direct deletion. The old suites' wrong `null.boom` expectation is corrected. `tools/conformance/bytecode_super_test.cpp` parses actual class methods, compiles their bodies, and runs the generated VM code, including a throwing key expression, a side effect and a hostile conversion hook; two negative controls stay refused. This is an isolated body test: the VM still refuses whole classes and object method literals. Four real programs are therefore tracked as refusals in the differential corpus, with their AST observations independently checked against Node. The prior Phase 793 suite and write-up overstated what hand-built opcode tests established; see the task and finding for the correction.

## Files

`src/js/JsEval.cpp`, `src/js/BytecodeCompiler.cpp`, `include/litebird/js/OpCode.hpp`, `tests/suites/815-delete-super-evaluates-the-computed-key.cpp`, `tools/conformance/bytecode_super_test.cpp`, `tools/conformance/test_bytecode_probe.py`, `tools/conformance/verify_bytecode_agreement.py` and `Makefile`.
