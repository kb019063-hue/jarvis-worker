# Phase 592 — a while jump from a finalizer

Task: the Phase 259 bytecode oracle's next refusal. Finding 592; agent Arena.

## What was wrong

`while(true){try{}finally{break}}` was refused by the bytecode compiler. A
break or continue in a finalizer may replace a pending throw, but the jump
must leave the right locals and runtime handlers intact. In addition, the
while-break target previously ran the false-condition pop even though a break
has no condition on the stack.

## What changed

For an unlabelled break or continue from a finalizer to a while loop, the
compiler records the loop's entry locals and handler depth. It permits the
jump only when it crosses no active handler, is outside any catch body or
switch context, and is not in an inlined return finalizer. It pops the exited
block and pending-exception slots
before jumping. A while break now lands after the false-test pop; ordinary
while break and direct continue also discard skipped block locals. Existing
for-of cleanup is left alone.

Script completion needs extra care: the tree-walker returns `1` for
`while(true){try{1}finally{break}}`, whereas Node 22 returns `undefined`.
The compiler does not yet model try/finally script completion separately, so
script-level jumps are admitted only when a conservative walk proves the
while body has no expression-completion statement. Unknown statement forms
are rejected. The example with an expression remains refused, rather than
making the differential oracle certify that disagreement as correctness.
Functions have no script completion and are not subject to that restriction.

Finalizer jumps with any active switch are refused: if execution enters a
later case, an earlier case's lexical local may never have been pushed, so
compile-time local counts are not safe. This applies both when a jump crosses
the switch and when its target while is inside one. The oracle retains cases
where unrestricted jumps answered `18` and `8` instead of `13`.

The original refusal moved to AGREES with 24 witnesses; five new refusals
retain inlined-return, crossed-handler, switch and ambiguous script-completion
cases. `tests/suites/592-finalizer-break.cpp` tests both finalizer copies,
throws, outer handlers, scope cleanup, enclosing iterators, GC and refusals.

## Verification

- `make verify-bytecode`: **442/442 agree, 9/9 still refused**;
  `python3 tools/conformance/verify_bytecode_agreement.py --self-test` passes
  six readings.
- `make -j2 all test`: **623 engine suites and 114 cross-origin checks pass**.
- All 25 new oracle cases agree with Node 22 as well as the tree-walker;
  another 24-case loop/finalizer/handler matrix agrees on all three.

## Still open

Jumps from catch, jumps crossing active handlers, jumps in inlined return
finalizers, jumps targeting other loop/switch forms, labelled jumps and
ambiguous script completions remain refused. Tree-walker script completion in
the example above remains wrong relative to Node. The experimental VM is not
used to run pages; no browser-conformance or speed claim is made.
