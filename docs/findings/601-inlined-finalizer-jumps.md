# Finding 601 — a finalizer jump lost its loop fixup

Phase 601; agent Arena.

## What was wrong

A break or continue to a while loop from a finalizer copied into a return's
unwind was refused: restoring the compiler's saved loop contexts would discard
the copy's forward-break and backward-continue fixups. A pending return value
also occupies a hidden stack slot until the finalizer replaces or preserves it.

## What changed

One level of inlined-finalizer while jumps is allowed under the existing safe
handler and loop conditions. Fixups in surviving contexts are propagated to
the saved loop contexts. Existing local cleanup drops a replaced return value;
a loop entirely inside the finalizer instead leaves it rooted. The guard also
remembers switches pruned during the unwind, whose skipped case declarations
make local-stack cleanup unsafe.

## Verification

`make verify-bytecode` reports **465/465 agree, 10/10 refused**;
`make -j2 all test` reports **628 suites and 114 cross-origin checks**.
`tests/suites/601-inlined-finalizer-jumps.cpp` includes the original refusal,
return-value side effects, multiple return sites, locals, nested handlers,
iterators, garbage collection and retained refusals. All 23 added agreement
scripts also agree with Node 22 (with a no-op `gc`).

## Still open

Jumping across a live handler, from a catch, through any active or pruned
switch, to non-while targets, or from a nested inlined finalizer remains
refused. Script completion and the experimental VM's wider limitations are
unchanged.
