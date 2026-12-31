# Relational operators convert left before right for `>` and `<=`

**Phase 1738** converts both operands, left first, before the
swapped comparison in the two relational forms that compare
right-to-left. §13.5.2 evaluates a relational expression's operands
left-to-right and converts them with `ToPrimitive` in that order;
only the comparison itself is reversed for `>` and `<=`. Both
evaluators called `js_less_than` on swapped operands, and the
helper converts its first argument first — so for `>` and `<=` the
right operand's `valueOf` ran before the left one's, while `<` and
`>=` (compared unswapped) were already right. Chromium 158 probed
differentially: `evalL, evalR, primL, primR` for all four operators;
Litebird answered primR-first for `>` and `<=`, including throwing
"y" where Chromium throws "x" when both conversions throw. The
tree-walker (`src/js/JsEval.cpp`) and the bytecode VM
(`src/js/VM.cpp`) now convert left, then right, then compare the
primitives swapped — the comparison-side conversions are the
identity on primitives, so nothing else changes. The suite is
[`tests/suites/1738-relational-operators-convert-left-before-right.cpp`](../../tests/suites/1738-relational-operators-convert-left-before-right.cpp).

## What changed

In `src/js/JsEval.cpp`: the `Greater`/`LessEqual` cases share one
body that converts `left`, then `right` (`js_to_primitive`, number
hint), then asks `js_less_than(rp, lp)`. In `src/js/VM.cpp`: the
four relational opcodes do the same for `OpGreater`/`OpLessEqual`
and keep the old call for `OpLess`/`OpGreaterEqual`.
`js_less_than` itself is unchanged.

## Verification

- Pinned test262 (2e58f87d8350):
  `language/expressions/greater-than/S11.8.2_A2.3_T1.js` and
  `language/expressions/less-than-or-equal/S11.8.3_A2.3_T1.js` pass
  (were the only two failures in those operators' directories).
  Full `language` scan 22,383 -> 22,385 pass with zero regressions;
  graded set unchanged at 15,669/15,686 (both directories sit
  outside it); js-conformance steady at 1202/1203.
- Chromium 158 differential probes: conversion order and throwing
  conversions for all four operators, expression-evaluation order
  via throwing getters — identical after the fix. The bytecode VM
  answered `LR` for `>` and `<=` through `bytecode_probe` directly,
  and `make verify-bytecode` agrees 1345/1345 with 0 failures.
- Suite 1738 passes alone; `make test` stops at the sandbox's
  rotating worker-startup timing assertion
  (`worker_concurrent_startup_nested_and_clean_shutdown`), which
  passes alone on this tree and is left for CI as in Phases
  1620/1647/1666/1694/1706.
- Deliberately not claimed, probed beside this: the four
  prefix/postfix-increment `ToPropertyKey`-once cases (Chromium
  converts twice, as Litebird does) and four of the five
  `with`-environment proxy cases (Chromium's trap log matches
  Litebird's on the get/call/set shapes).
