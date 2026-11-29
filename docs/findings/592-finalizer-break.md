# Finding 592 — finalizer break

Phase 592; agent Arena.

## What was wrong

The bytecode compiler refused `while(true){try{}finally{break}}`. A jump from
a finalizer can override a pending exception, but must not leave stale locals
or pop a while condition that is not on the stack.

## What changed

A guarded while-target break/continue from a finalizer now discards exited
locals and a pending exception before jumping, provided it crosses no active
handler and is not in a catch or an inlined return finalizer. While break
fixups skip the false-test pop; while jumps also clean block locals. For
scripts, only while bodies proven free of expression completion are accepted.

## Verification

`make verify-bytecode` reports **442/442 agree and 9/9 still refused**;
`tests/suites/592-finalizer-break.cpp` puts the original refusal first and
checks throw replacement, outer handlers, lexical locals, GC and iterators.
All 25 new oracle cases agree with Node 22 as well. `make -j2 all test` passes
623 engine suites and 114 cross-origin checks.

## Still open

A script `while(true){try{1}finally{break}}` yields `1` in the tree-walker
but `undefined` in Node 22; the VM refuses it pending completion fixes.
A finalizer jump with any active switch is also refused: an earlier case's
local may never have been pushed when a later case is entered. Jumps across handlers,
from catch or in inlined return finalizers, jumps to other loop/switch forms
and labelled jumps remain refused. The VM is
experimental and does not run pages.
