# Phase 666 — a rest shadow of an array catch binding

Task: the Phase 259 bytecode oracle's nested rest-shadow refusals.
Finding 666; agent Arena.

## What was wrong

The bytecode compiler refused `try{throw [1]}catch([a]){{let [...a]=[3];a}}`
and its elided counterpart. It already supported iterator-based rest bindings,
but admitting a broader class of shadows would expose unimplemented TDZ and
unsafe scope behavior. A rest binding also drains the iterator before the name
is initialized, so iterator failures, GC and outer cleanup need testing.

## What changed

The existing safe single-array-shadow guard accepts the single identifier as a
final rest target, optionally preceded by elisions. It retains the first-direct-
statement, nested-block `let`, literal-only source (at most 255 elements),
and no active or pruned switch requirements. The existing `OpIteratorDrain`
creates the fresh rest array only after the source is exhausted. Values held in
its native vector retain handles across collection; no new VM storage is added.
Nested and multiple targets, defaults, nonliteral sources, `const`, `var`,
prior statements, and other TDZ-sensitive patterns remain refused.

## Verification

- `make verify-bytecode`: **673/673 agree and 48/48 refused**; the six-reading
  self-test passes. Two original refusals and 21 witnesses now agree, with 11
  new guarded refusals.
- All 23 new agreement cases independently match Node 22, the tree-walker and
  the VM. An exploratory 972-case matrix over catch patterns, source literals,
  rest/elision forms, blocks, loops, finalizers and completions also matches.
- `make -j2 all test`: **683 engine suites and 114 cross-origin checks pass**.
  `tests/suites/666-catch-rest-shadow.cpp` exercises empty and nonempty rest,
  shadows and control flow, custom iterator exhaustion, next/done/value errors,
  outer iterator cleanup, GC during accumulation, the 255/256 element boundary
  and retained guard refusals.
- Focused `make -j2 asan-suite SUITE=tests/suites/666-catch-rest-shadow.cpp`
  passes ASan/UBSan. General, JS, DOM, URL and XML conformance, WPT, and
  tree/XML differential checks pass. WPT has 9570/9824 passing with 254 listed
  failures; XML checks 4000 differential documents and 3000 round trips with
  no unexpected differences.

## Still open

TDZ-sensitive and complex destructuring shadows, nested or multiple targets,
nonliteral sources, switches and direct eval remain outside this guarded
slice. The bytecode VM remains experimental and does not run browser pages.
