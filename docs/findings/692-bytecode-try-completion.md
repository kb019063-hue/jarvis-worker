# Finding 692 — nested eval did not test direct VM completions

Phase 692; agent Arena.

## What was wrong

A script compiled directly by the bytecode VM could inherit an earlier value
for an empty try/finally or discard a value written by an if arm or loop body.
The existing `eval('...')` tests ran the inner source through the tree-walker,
so they did not reveal those direct-bytecode mismatches.

## What changed

A try/finally arm now clears its completion at entry, and `if` and loop exits
retain their body completion rather than clearing it unconditionally. Existing
script jump refusals remain unchanged.

## Verification

**749/749 oracle agreements and 56/56 refusals** pass. The 52 new direct
scripts and independent matrices of 944 normal try/catch/finally and 384
if/loop cases match Node 22, the tree-walker and VM. **708 engine suites and
114 cross-origin checks** pass; the new suite checks nested handlers, control
flow and GC roots.

## Still open

Potentially nonempty script jumps across handlers, labelled jumps, and the
Phase 682 inlined-finalizer completion concern remain open. The probe's AST
eval interface masks uncaught errors; the VM does not run browser pages.
