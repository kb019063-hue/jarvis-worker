# A for loop's initializer value is not its completion value

**The completion value of a classic `for` statement does not include
its initializer expression.** §13.7.4.7 evaluates the head expression
and discards the value; §13.7.4.8's `ForBodyEvaluation` starts from
`undefined` and keeps only the body's non-empty completions (a
`break` returns the value accumulated so far). Litebird's `exec_for`
seeds the loop's completion with the initializer's value, and the
seed survives exactly when the body never supplies a value of its
own: `eval("for(false;false;false);")` answers `false`,
`eval('for (runA = true; runA; runA = false) { }')` answers `true`,
and `eval('for (5;;) { break; }')` answers `5`, where Chromium 158
answers `undefined` for all three. A `var` initializer does not leak
(there is no expression value to seed from), and every case where the
body completes with a value already overwrites the seed correctly —
as do `while`, `do…while`, `for…in` and `for…of`, probed
differentially against Chromium 158. Measured on the pinned test262
(2e58f87d8350): `language/eval-code/direct/cptn-nrml-empty-for.js`,
`language/eval-code/indirect/cptn-nrml-empty-for.js` and
`language/statements/for/cptn-expr-expr-iter.js` fail on this alone.
The neighbouring `language/statements/for-in/S12.6.4_A7_T2.js`
failure — a property deleted during enumeration is still visited —
is a different defect (enumeration, not completion) and stays its
own row.

## Files

`src/js/JsEval.cpp` (`exec_for`; #1474 also names this file for the
object spread — a different region)

## Described in

Phase 1706 / finding 1706; ECMA-262 §13.7.4.7–13.7.4.8; test262
`language/eval-code/direct/cptn-nrml-empty-for.js`,
`language/eval-code/indirect/cptn-nrml-empty-for.js`,
`language/statements/for/cptn-expr-expr-iter.js` at the pinned commit.
