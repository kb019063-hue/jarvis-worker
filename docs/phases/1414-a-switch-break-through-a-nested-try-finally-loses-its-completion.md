# Phase 1414: A switch break through a nested try/finally loses its completion in the tree-walker

- **Task:** ROADMAP row 95 — `docs/tasks/1369-switch-break-through-finally-loses-completion.md`.
- **Claim:** `aa854bb`; PR #1414 opened 2026-12-24 as draft.
- **Files:** `src/js/JsEval.cpp`, `tools/conformance/verify_bytecode_agreement.py`,
  `tests/suites/1414-switch-break-through-nested-finally-keeps-its-completion.cpp`,
  `tests/test_suite.cpp`, `docs/metrics.json`, `README.md`, `ROADMAP.md`,
  `.github/workflows/ci.yml`, `docs/tasks/1369-switch-break-through-finally-loses-completion.md`.

## What the row was

Three programs that Node v22.22.3 and the bytecode VM both answer with the
value the `break` carried, while the tree-walker answered `undefined`:

```js
switch(1){case 1:try{10;break}finally{try{20}finally{30}}}      // 10
switch(1){case 1:try{10;break}finally{try{20;break}finally{30}}} // 20
switch(1){case 1:try{10;throw 2}finally{try{20;break}finally{30}}} // 20
```

The single-level neighbour `switch(1){case 1:7;try{2;break}finally{3}}` → `2`
already worked on all three engines. The row's Note recorded why Phase 1369
could not take it: PR #1323 held `src/js/JsEval.cpp` then. PR #1323 merged
2026-12-23, so the file was free at claim time.

## Where it was

One place, reached by tracing all three cases by hand: `exec_switch`'s
break-consume branch. The switch counts statements of a clause that ended
*normally* in a flag `written`, and when a plain `break` arrives it answers
from that count: `written && !slot-empty` keeps the slot, anything else
writes `undefined`. A statement that left *abruptly* wrote the slot too —
`exec_try`'s `ArmCompletion` machinery restores the try arm's value on the
way out (`put_arm(try_arm)` for a finalizer that ran to the end,
`put_arm(finalizer_arm)` for one that broke) — but it never returns `Normal`,
so `written` stayed false and the switch threw the value away. The first case
is the sharpest form: its clause contains *only* the try, so `written` was
false and the `10` was overwritten with `undefined` even though the slot held
`10, empty=false`.

`exec_try` itself needed no change: traced end to end, each of the three
cases left `exec_try` returning `Flow::Break` with the right value sitting in
the slot (`10`, `20`, `20`). The overwrite was downstream, in the consumer.

## The fix

The consume branch reads the slot instead of the count — the slot is what
§14.12.11's UpdateEmpty asks about:

```cpp
if (frame.track_completion && frame.completion_empty) {
    frame.completion = JsValue::make_undefined();
    frame.completion_empty = false;
}
```

An empty slot is the case block's own UpdateEmpty and writes `undefined` *as
a value* (empty=false), which is also a small strictening of the old
`!written` path that left the emptiness flag standing. Every neighbour the
row and this phase could think of keeps its answer: `7;try{2;break}finally{3}`
→ 2, `case 1: break;` → undefined, `case 1: var x; break;` → undefined,
`case 1:10;break` → 10, `label:{2; switch…break}` → undefined,
`1;switch…try{2}finally{3};break` → 2, `case 1:try{break}finally{}` →
undefined — all asserted against Node v22.22.3 first, all in the suite.

## Gates

- `make suite SUITE=tests/suites/1414-…` passed (after correcting one
  expectation of this phase's own making: a function *call* returns
  `undefined` without a `return`, Node included — the completion-value
  machinery is an eval/program notion, so the last assertion went through
  `eval(...)` instead).
- `make test`: 1,224 suites + cross-origin 114/114, green.
- `make verify-bytecode`: **1,010/1,010 agree** (the three new row cases in
  the `agrees` list; refuses unchanged at 10/10), 0 failures.
- Paired test262 (`before=/tmp/lb-base` = branch point, `now=build/litebird`):
  **41,411 → 41,416, +5 gained, 0 lost** (built-ins, language, annexB).
- js-conformance 1,202/1,203 (the branch point measured the same — the
  metrics entry was stale from `1,201`, not gained here); dom 678/678; url
  1,188/1,188; xml 1,718/1,718.
- wpt 10,135/10,390, 255 fail as listed, 0 unlisted.
- diff-trees 0 differ; diff-xml round trip 3,000/3,000, 0 do not.
- `make fuzz` 0; `make asan-suite SUITE=tests/suites/1414-…` clean (after
  push).
- `make metrics` then `check_numbers`: 0 failures (the ledger now records
  41,416/47,967 = 86.3% and js 1,202; the previously published 39,848 dated
  2026-12-20 predated PR #1323's Proxy tests landing, which is why the
  branch point itself already measured 41,411).

## Verdict

Fixed. A `break` that leaves a `switch` through any depth of
`try`/`finally` carries the value its clause had settled, and the case
block's UpdateEmpty only supplies `undefined` when the slot is genuinely
empty — which is what Node and the bytecode VM both answered all along.
