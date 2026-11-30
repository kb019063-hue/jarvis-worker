# Phase 648 — elisions in a catch binding shadow

Task: the Phase 259 bytecode oracle's nested array-shadow elision refusal.
Finding 648; agent Arena.

## What was wrong

Phase 634 admitted a single-name, literal-source nested `let` shadow of an
array catch binding but still refused `try{throw [1]}catch([a]){{let [,a]=[3,4];a}}`.
The existing array binding machinery already stepped over elisions, but an
independent Node comparison showed that it incorrectly read `value` from each
custom iterator result, even for a discarded element: Node produced `vr/2`
where both the tree-walker and bytecode VM produced `vvr/2`. A failure in a
result's `done` or `value` getter also incorrectly called that iterator's
`return`; Node does not close the iterator for a failed iterator step.

## What changed

The shared iteration cursor can step an elision without reading the result's
`value`. The tree-walker uses this for array binding and assignment, and the
VM emits a dedicated `OpIteratorSkip`. The built-in array fast path must still
read the array index: a built-in array iterator's own `next` performs that
read. Iterator-step failures (including non-object results and throwing `done`
or `value` getters) now suppress that iterator's close, while an enclosing
iterator still closes on the abrupt nested binding and defaults that throw
still close their iterator.

The existing safe nested-shadow guard admits elisions before or after its
single identifier. It still requires a first-statement `let` in a deeper
block, no active or pruned switch, and a literal-only source array of at most
255 elements. Defaults, rest, nested or multiple targets, nonliteral sources,
const, var and TDZ-sensitive forms remain guarded.

## Verification

- `make verify-bytecode`: **611/611 agree and 45/45 refused**; six self-test
  readings pass. One refusal and 25 witnesses now agree, with eight new
  guarded refusals.
- All 26 added agreement scripts independently match Node 22, tree-walker
  and VM. A 1,296-case matrix over catch patterns, source arrays, elision
  placement, blocks, loops, finalizers and completions also matched all three.
- `make -j2 all test`: **667 engine suites and 114 cross-origin checks pass**.
  The new suite checks built-in and custom iterators, skipped value getters,
  abrupt step and close, nested cleanup, catch slot restoration, loops,
  return, GC and guarded refusals. Destructuring assignment is checked in the
  tree-walker separately because the VM still refuses it.
- Focused `make -j2 asan-suite SUITE=tests/suites/648-catch-shadow-elisions.cpp`
  passes under ASan/UBSan. An initial parallel engine/sanitizer run exhausted
  sandbox memory; both were rerun successfully, one at a time.
- General, JavaScript, DOM, URL and XML conformance, WPT and tree/XML
  differential gates pass; WPT is 9570/9824 with all 254 failures listed.
  XML differential checked 4000 documents and 3000 round trips without an
  unexpected difference.

## Still open

General TDZ and const enforcement, rest and nested shadow patterns, multiple
bindings, nonliteral sources, direct eval, switches and VM closures remain
outside the permitted shadow slice. The VM is not the browser execution path.
