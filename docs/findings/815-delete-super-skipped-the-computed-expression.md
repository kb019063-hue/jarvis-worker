# Finding 815 — `delete super` skipped its computed-key expression

Phase 772 rejected a super-property deletion before evaluating any part of the operand; Phase 793 copied that order into the bytecode compiler. This skipped observable computation and swallowed its exceptions. On Node 22.22.3, `class A { m() { delete super[null.boom]; } } new A().m()` throws `TypeError`, but the old tree-walker threw `ReferenceError`. Likewise, `delete super[(n++, 'x')]` increments `n` before throwing `ReferenceError`; the old implementation left it unchanged.

Evaluating the expression is not the same as converting its result. For `delete super[(n++, key)]`, where `key.toString` throws, Node increments `n` once and then throws `ReferenceError` without calling `toString`. A null super base does not replace that error with a base-access `TypeError`.

The previous Phase 793 suite built `OpDeleteSuper` instructions by hand; its purported compiler check ignored its source and never invoked the compiler, despite the phase write-up claiming otherwise. It did not demonstrate compilation or an end-to-end class differential. Phase 815's separate test parses real class methods, compiles their bodies and executes the resulting bytecode, while retaining whole-class and object-method programs as explicit compiler refusals. Whole-script VM support for those forms remains open.
