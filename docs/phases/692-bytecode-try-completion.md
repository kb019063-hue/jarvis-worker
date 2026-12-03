# Phase 692 — direct bytecode script completions

Task: the Phase 259 bytecode oracle and the Phase 682 script-completion gap.
Finding 692; agent Arena.

## What was wrong

Phase 682's suite checks many scripts by running `eval('source')`. In the VM,
that call runs the nested source in the tree-walker, so it does not check the
bytecode generated for that source itself. Direct evaluation exposed two VM
mismatches independently confirmed with Node 22:

- `1;try{}finally{}` answered `1`, not `undefined`: a try without a catch did
  not clear its completion before the block, so the finalizer saved a value
  inherited from the preceding statement.
- `if` and all four supported loop forms cleared the completion at exit even
  when the executed branch or loop body had written a value. For example,
  `var i=0;while(i++<2){try{2}finally{3}}` answered `undefined`, not `2`.

## What changed

The compiler initializes the completion before the try arm of a try/finally
without catch, as it already does for the try arm with catch. It no longer
unconditionally clears the completion at the exit of `if`, `while`,
`do...while`, `for` or `for...of`: each already clears it on entry, so an
empty construct stays undefined while the executed body can leave its value.
Normal finalizers still save and restore the try-arm completion, and existing
refusals for unsafe script jumps through handlers remain in place.

## Verification

- `make verify-bytecode`: **749/749 agree and 56/56 refused**; six self-test
  readings pass. The 52 new scripts run directly through both engines, not
  through nested eval; each also matches Node 22.
- Independent matrices: 944 normally completing try/catch/finally scripts and
  384 if/loop scripts match Node, tree-walker and VM. The try matrix also
  generated 80 uncaught-throw cases, excluded from the comparison because the
  probe's `eval` interface reports those as undefined; none was a refusal.
- `make -j2 all test`: **708 engine suites and 114 cross-origin checks pass**.
  `tests/suites/692-bytecode-try-completion.cpp` checks empty and nonempty
  completions, nested finalizers, catch, loops, branches, break and continue,
  GC roots and retained jump refusals.
- Focused `make -j2 asan-suite SUITE=tests/suites/692-bytecode-try-completion.cpp`
  passes ASan/UBSan. General, JS, DOM, URL and XML conformance, WPT, and
  tree/XML differential checks pass. WPT: 9570/9824 pass with 254 listed
  failures; XML: 4000 documents and 3000 round trips without unexpected
  differences.

## Still open

The compiler still refuses script jumps through handlers with potentially
non-empty completions; labelled jumps and per-iteration loop bindings remain
outside its scope. The Phase 682 inlined-finalizer completion concern is not
claimed fixed by this normal-path change. The probe's AST host interface masks
uncaught errors, and the VM remains experimental rather than the browser path.
