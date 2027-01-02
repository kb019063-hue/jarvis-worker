# A tagged template or logical assignment may not take a call as its target

**Phase 1782** refuses those targets at parse time, in
`src/js/JsParser.cpp`. In sloppy code a plain call in an assignment
position parses and throws a runtime ReferenceError — the parser's
call-target desugar evaluates the call, then throws before the
store — and that web-compat form is right for plain calls. Two
shapes around it are parse-time SyntaxErrors in every mode instead:
a tagged template is never a valid target (`f()`` = 1`, `++f()``,
`for (f()`` in o)`), and a logical assignment (`&&=`, `||=`, `??=`)
requires a simple target, which a call or tagged template is not
(`f() &&= 1`). The desugar gate was keyed on `is_call_expression`
alone — a predicate that covers tagged templates as well as calls —
applied for every operator and at all four target sites
(assignment, prefix, postfix, for-head), so all nine shapes
executed here where Chromium 158 refuses them at parse time. The
gate now drops the desugar for the logical operators and for
tagged-template targets, letting those fall through to the existing
invalid-left-hand-side failures; plain calls keep the runtime form
in sloppy code, and strict code refused everything already.
Chromium 158 probed differentially (45 shapes across assignment,
prefix/postfix, for-heads, strict and sloppy): identical answers
after the fix — SyntaxError for every tagged-template target and
every logical-assignment call target; ReferenceError for plain
`f() = 1`, `f() += 1`, `f() ^= 1`, `f() <<= 1`, `f() **= 1`,
`++f()`, `for (f() in o)` in sloppy code; valid neighbours
(tagged-template and call statements, member targets of logical
assignment) still run. The suite is
[`tests/suites/1782-a-tagged-template-or-logical-assignment-may-not-take-a-call-as-its-target.cpp`](../../tests/suites/1782-a-tagged-template-or-logical-assignment-may-not-take-a-call-as-its-target.cpp).

## What changed

In `src/js/JsParser.cpp` only. `parse_assignment`: inside the
sloppy-call desugar, a logical operator or a `TaggedTemplate`
left-hand side now skips the desugar and reaches the
invalid-left-hand-side `fail()` — the same failure strict code
already took. `parse_unary` (prefix), `parse_postfix`, and
`parse_for_statement`'s for-head: a `TaggedTemplate` target fails
in every mode; a plain call there keeps the desugar. No evaluator
changes: the refusal is the parser's, shared by the tree-walker
and the bytecode VM.

## Verification

- Pinned test262 (2e58f87d8350): the six
  `language/expressions/assignmenttargettype` templateliteral cases
  (direct and parenthesized, call-tagged and member-tagged) and the
  `language/expressions/logical-assignment`
  `lgcl-{and,or,nullish}-assignment-operator-non-simple-lhs` cases
  pass — nine in all. Full `language` scan against the same-base
  before-binary (2ad04f9): 22,377 -> 22,386 pass, exactly those
  nine fixed, zero regressions.
- Graded set (the runner's 21 default directories) unchanged at
  15,669/15,686; both directories sit outside it, and its 17
  failures are the known claimed families (SharedArrayBuffer
  absence, TCO, object-spread/rest proxy, private fields on
  non-extensible objects). js-conformance 1203/1203, unchanged —
  the base already measured it (the 1202 in docs/metrics.json is
  the 20 December ledger figure, predating this base).
- Chromium 158 differential probes (45 shapes, above): identical
  answers after the fix. `make verify-bytecode` agrees with 0
  failures — the refusal is parse-time, so the two evaluators
  cannot disagree, and the oracle confirms the refusal set is
  unchanged.
- Suite 1782 passes alone; `make -j2 test` stops at suite 906's
  200 ms allowance (228 ms under full-suite load; 14 ms and
  passing alone), left for CI as in earlier phases. That allowance
  has failed on `main` itself (run 52913059398); the board (#219)
  refuses new comments at 2500+, so the landing session is told
  here instead.
