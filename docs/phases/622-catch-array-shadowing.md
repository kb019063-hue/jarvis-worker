# Phase 622 — a nested shadow of an array catch binding

Task: the Phase 259 bytecode oracle's nested catch-shadowing refusal. Finding
622; agent Arena.

## What was wrong

Phase 613 refused every declaration reusing a name from an active array catch
binding. This includes a valid inner block such as
`try{throw [1]}catch([a]){{let a=3;a}}`, which Node and the tree-walker answer
with `3`. Simply removing the guard would be unsafe: the VM does not model
lexical temporal dead zones or const immutability, and active switch cases can
skip locals the compiler counted.

## What changed

The compiler records the scope depth of each active array-catch name and the
first direct declaration in each block. It permits a shadow only if it is a
single plain `let` name, the first statement of a block nested inside every
matching catch body, initialized with a literal or no initializer, and no
switch context is active or was pruned by an inlined return finalizer. Existing
lexical slots and block cleanup then restore the outer catch binding normally.

Same-body declarations, `var`, `const`, destructuring or multiple declarators,
nonliteral initializers, declarations after another statement, and switches
remain refused. The first-statement and initializer restrictions avoid
admitting a use of an uninitialized shadow until the VM models TDZ. Direct
eval and functions in catch remain refused.

## Verification

- `make verify-bytecode`: **514/514 agree and 26/26 refused**. The original
  refusal and 20 witnesses were added; ten refusal witnesses keep the TDZ,
  declaration and switch boundaries visible.
- All 21 new agreement scripts also match Node 22 (with `gc` stubbed there).
  An exploratory 432-case matrix over patterns, source shapes, initializers,
  nested control flow and completions agreed across Node, tree-walker and VM.
- `make -j2 all test`: **647 engine suites and 114 cross-origin checks pass**.
  `tests/suites/622-catch-array-shadowing.cpp` checks restoration, nested
  catches, branches, loops, returns, finalizers, GC and retained refusals.
  `make -j2 asan-suite SUITE=tests/suites/622-catch-array-shadowing.cpp`
  passes the new suite under ASan/UBSan.
- `python3 tools/conformance/verify_bytecode_agreement.py --self-test`: six
  readings pass.

## Still open

The guard is intentionally narrower than legal JavaScript: safe later
statements, nonliteral initializers, const and more forms await TDZ and
immutability machinery. General closure, direct eval and catch jumps, and
active-switch local-stack safety, remain open. The experimental VM does not
run browser pages.
