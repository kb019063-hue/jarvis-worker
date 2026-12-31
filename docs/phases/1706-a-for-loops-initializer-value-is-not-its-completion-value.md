# A for loop's initializer value is not its completion value

**Phase 1706** moves one line in `exec_for`: the completion tracking
is cleared after the initializer runs, not before. §13.7.4.7
evaluates a `for` head expression and discards its value, and
§13.7.4.8's `ForBodyEvaluation` answers from `undefined`, keeping
only the body's non-empty completions. The code already said so —
"A loop answers for its body from its own start; the clear comes
after the initializer" — but the clear stood before the initializer,
so an expression initializer's value seeded the frame's completion
and survived whenever the body wrote no value of its own:
`eval("for(false;false;false);")` answered `false` and
`eval('for (runA = true; runA; runA = false) { }')` answered `true`.
Chromium 158 probed differentially: those, and
`eval('for (5;;) { break; }')` -> `5`, are the only divergences among
seventeen completion shapes (body values always overwrote the seed;
a `var` initializer has no value to seed with; `while`, `do…while`,
`for…in` and `for…of` were already right). All now match. The suite
is
[`tests/suites/1706-a-for-loops-initializer-value-is-not-its-completion-value.cpp`](../../tests/suites/1706-a-for-loops-initializer-value-is-not-its-completion-value.cpp).
The neighbouring enumeration defect (`S12.6.4_A7_T2`: a property
deleted during `for…in` enumeration is still visited) is a different
mechanism and remains open as its own row.

## What changed

In `src/js/JsEval.cpp`, `exec_for` only: `frame.completion_empty` is
cleared after `exec(stmt->init)` instead of before it, with the
comment that already described the intended order left in place and
the reason recorded. Nothing else reads the initializer's completion
value; the test and update expressions were already evaluated
through `evaluate`, never through the completion-tracking `exec`.

## Verification

- Pinned test262 (2e58f87d8350): the three completion cases pass —
  `language/eval-code/direct/cptn-nrml-empty-for.js`,
  `language/eval-code/indirect/cptn-nrml-empty-for.js`,
  `language/statements/for/cptn-expr-expr-iter.js`. Full `language`
  scan 22,380 -> 22,383 pass with zero regressions; graded set
  unchanged at 15,669/15,686 (all three directories sit outside it).
- Chromium 158 differential probe (17 completion shapes): identical
  answers after the fix, the enumeration case excepted and measured
  as the separate defect above.
- Bytecode agreement: `make verify-bytecode` 1345/1345 cases agree,
  0 failures — the VM did not share the seeding order.
- Suite 1706 passes alone; `make test` stops at the sandbox's timing
  assertion in suite 906 (228 ms against a 200 ms allowance under
  full-suite load; 40 ms alone on this tree), left for CI as in
  Phases 1620/1647/1666/1694. js-conformance steady at 1202/1203.
