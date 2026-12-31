# A call as assignment target was a SyntaxError

**Every call on the left of an assignment was refused at parse
time.** `f() = g()`, `f() += g()`, `++f()`, `f()++` and
`for (f() of xs)` all died in the parser with "Invalid
left-hand side", in sloppy code as in strict. The pinned
semantics are web-compat host semantics adopted in 2025: where a
host supports runtime errors for function call assignment
targets, a sloppy call target is *evaluated* (callee, this,
arguments — the call really happens) and a ReferenceError is then
thrown before the right-hand side evaluates and before the
call's result is converted; only strict code keeps the early
SyntaxError, because IsStrict of the call expression makes the
target invalid outright. Seven annexB files
(`language/expressions/assignmenttargettype/callexpression*`,
plus the `async`-named cover-grammar case) measure the order
exactly — the call happens, `valueOf` on its result does not,
the right-hand side does not — and all failed (annexB stood at
10 failures of 1,086 at the pinned commit `2e58f87d8350`; the
graded set, which excludes annexB, stood at 15,669 of 15,686 and
stands there still).

Fixed in Phase 1765 by desugaring in the parser: in sloppy code a
call (or tagged template) target becomes the call followed by a
synthetic immediately-invoked throw, at the assignment, prefix
and postfix validation sites and in the for-in/of head. annexB
now stands at 3 failures (finding 1765).
[phase](../phases/1765-a-call-as-assignment-target-is-a-runtime-reference-error.md),
[finding](../findings/1765-the-throw-is-after-the-call-so-the-parser-can-carry-it.md).

## Files

- `src/js/JsParser.cpp`
- `tests/suites/1765-a-call-as-assignment-target-is-a-runtime-reference-error.cpp`
