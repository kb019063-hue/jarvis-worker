# A call as assignment target is a runtime ReferenceError in sloppy code

**Phase 1765, finding 1765.** Three validation sites in
`src/js/JsParser.cpp` (`is_assignable` failures in assignment,
prefix update and postfix update) plus the for-in/of head
conversion now divert a call-expression target — `Call` or
`TaggedTemplate` — in non-strict code to
`wrap_call_assignment_target`: a `SequenceExpr` of the call
itself followed by `(() => { throw new
ReferenceError("Invalid assignment target"); })()`, built by
hand from `FunctionNode`/`BlockStmt`/`ThrowStmt`/`NewExpr`
nodes. The right-hand side of an assignment is still parsed (its
tokens must be consumed) and discarded unevaluated; update
operands are replaced wholesale. Strict code takes the existing
`fail()` path unchanged, so `eval('"use strict"; f() = 1')` is
the SyntaxError it was.

The for-head form desugars the whole statement to a block —
iterable expression, call expression, throw statement — because
the head's target is a `Pattern` by the time the conversion
fails, and there is no expression position left to carry the
sequence. It evaluates the iterable before the call, matching
the head-evaluation order, but it does not run the iterator
protocol (no `@@iterator` call, no step): the deviation is
recorded in the code and in finding 1765, and no pinned case
observes it.

Suite 1765 pins the evaluation order for `=`, compound
assignment, both updates, for-of and for-in, the `async`-named
case, strict-mode SyntaxErrors (call not evaluated), and that
ordinary and member targets are untouched. Suites 586, 1593 and
526 pass unchanged.

Measured at the pinned commit `2e58f87d8350`: `annexB` 10
failures of 1,086 → **3** (the seven
`assignmenttargettype/callexpression*` files gained, none lost);
the graded set identical at 15,669 of 15,686.
