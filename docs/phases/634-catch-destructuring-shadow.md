# Phase 634 — a destructuring shadow of an array catch binding

Task: the Phase 259 bytecode oracle's nested destructuring-shadow refusal.
Finding 634; agent Arena.

## What was wrong

Phase 622 accepted a narrow nested `let` shadow of an array catch binding,
but still refused `try{throw [1]}catch([a]){{let [a]=[3];a}}`. Simply allowing
all destructuring would be unsafe: initializers or defaults can read the new
binding before initialization, and the VM does not implement the lexical TDZ.

## What changed

The existing first-statement, nested-scope, `let` and no-switch guards now also
accept a one-element array binding whose sole target is a name with no default
or rest, when its initializer is an array literal of at most 255 primitive
literal elements. The array count is limited because `OpNewArray` has a
one-byte operand. The existing iterator-based binding machinery still acquires,
pulls and closes overridden iterators; a shadow slot is popped at the end of
its block or by the existing guarded catch-jump cleanup.

Defaults, multiple or nested bindings, rest and holes, nonliteral array
sources, oversized arrays, later declarations, `const`, `var`, active or
pruned switches, direct eval and other TDZ-sensitive forms remain refused.
Existing general VM closure and TDZ limitations remain.

## Verification

- `make verify-bytecode`: **559/559 agree and 40/40 refused**. The original
  refusal and 24 witnesses were added; eleven new refusal witnesses preserve
  TDZ, pattern, declaration and switch boundaries.
- All 25 new agreement scripts also match Node 22 (with `gc` stubbed there).
  An exploratory 432-case matrix over patterns, array sources, nested control
  flow and completions agreed across Node, tree-walker and VM.
- `make -j2 all test`: **656 engine suites and 114 cross-origin checks pass**.
  `tests/suites/634-catch-destructuring-shadow.cpp` covers scopes, return,
  catch jumps, iterator overriding, abrupt close, GC, and the 255/256 operand
  boundary. The tree-walker and VM TestPages have separate lifetimes so an
  iterator-prototype mutation in one realm cannot affect the other's setup.
- `python3 tools/conformance/verify_bytecode_agreement.py --self-test`: six
  readings pass. Focused `make -j2 asan-suite SUITE=tests/suites/634-catch-destructuring-shadow.cpp` passes under ASan/UBSan.
- General, JavaScript, DOM, URL and XML conformance, WPT and tree/XML
  differentials pass. WPT: 9570/9824 pass with all 254 failures listed. XML:
  4000 differential documents and 3000 round trips, no unexpected differences.

## Still open

The permitted pattern and source are intentionally narrower than valid
JavaScript. More complex bindings, TDZ and const semantics, active-switch local
stack safety, direct eval and the VM's general closure limitations remain.
The experimental VM does not run browser pages.
