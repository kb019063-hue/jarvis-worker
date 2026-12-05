# Phase 815 — `delete super` evaluates its computed key expression

Task: [the super-property deletion task](../tasks/772-a-delete-of-a-super-property-is-a-reference-error.md). Finding: [815](../findings/815-delete-super-skipped-the-computed-expression.md).

Phases 772 and 793 conflated evaluation of a computed expression with conversion of its result to a property key. Before this change the tree-walker and compiler skipped the expression completely. Node 22.22.3 instead increments a side effect and propagates an exception in that expression before rejecting the deletion; it does not call `toString` on the resulting object and does not check a null super base.

`JsInterpreter::eval_unary` first obtains the `this` binding, then evaluates a computed `SuperMember` expression once before throwing `ReferenceError`, without converting its result. An uninitialized `this` in a derived constructor therefore throws before the key runs, as test262 specifies. Node 22.22.3 instead runs that key; the other Node witnesses use initialized `this`. The bytecode compiler emits the expression and a pop before `OpDeleteSuper`; unsupported key expressions still refuse compilation. Its isolated-body test has no method receiver initialization: whole-class VM support, including the uninitialized-`this` ordering, remains open. Ordinary delete is unchanged.

`tests/suites/815-delete-super-evaluates-the-computed-key.cpp` checks side effects, abrupt completion, skipped conversion, null base, object and static methods, and direct deletion. The old suites' wrong `null.boom` expectation is corrected. `tools/conformance/bytecode_super_test.cpp` parses actual class methods, compiles their bodies, and runs the generated VM code, including a throwing key expression, a side effect and a hostile conversion hook; two negative controls stay refused. This is an isolated body test: the VM still refuses whole classes and object method literals. Four real programs are therefore tracked as refusals in the differential corpus, with their AST observations independently checked against Node. The prior Phase 793 suite and write-up overstated what hand-built opcode tests established; see the task and finding for the correction.

## Verification

- Full test262 at `2e58f87d8350`: 47,967 tests run, 830 modules skipped; before and after both pass 37,913, with no gains or regressions. An intermediate version that omitted the `this` check lost `super-property-uninitialized-this.js`; the final version restores it.
- `make -j2 all test verify-bytecode`: 812 engine suites, 114 cross-origin checks, 798/798 agreement and 52/52 compiler refusals pass. Node checks the real-script witnesses; a compiler test linked to the old compiler fails the `null.boom` control as intended.
- The focused suite passes ASan/UBSan. General/JS/DOM/URL/XML conformance, WPT, tree/XML differentials and serial fuzz pass. WPT has 254 listed failures and none unexpected.

## Files

`src/js/JsEval.cpp`, `src/js/BytecodeCompiler.cpp`, `include/litebird/js/OpCode.hpp`, `tests/suites/815-delete-super-evaluates-the-computed-key.cpp`, `tools/conformance/bytecode_super_test.cpp`, `tools/conformance/test_bytecode_probe.py`, `tools/conformance/verify_bytecode_agreement.py` and `Makefile`.
