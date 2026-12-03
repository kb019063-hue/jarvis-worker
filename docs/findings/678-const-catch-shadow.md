# Finding 678 — const catch shadows remained refused

Phase 678; agent Arena.

## What was wrong

First-statement nested const shadows of an array catch binding were refused
because the VM originally lacked const enforcement. Phase 650 added checked
local const writes; the catch guard had not been revisited. The oracle's
`eval` path also masks uncaught script throws as an undefined host value,
while the VM entry point throws, so the original uncaught cases cannot be
counted as ordinary probe agreements.

## What changed

The narrow safe shadow guard now permits `const` with the same literal-source,
scope and switch restrictions as `let`. Existing checked local operations
raise TypeError on writes. Caught variants are compared by the oracle; the
original uncaught scripts are separately tested via raw tree-walker `run` and
VM execution, both of which throw TypeError like Node.

## Verification

The oracle reports **697/697 agree and 56/56 refused**, with 24 added caught
or value witnesses and 12 guard witnesses. All 24 cases and a 432-case matrix
match Node 22, tree-walker and VM. **699 engine suites and 114 cross-origin
checks** passed; the new suite also checks iterator failure, GC and slot reuse.

## Still open

The uncaught-error probe interface distinction remains. Ordinary block TDZ,
complex patterns and initializers, active switches and direct eval remain
outside this slice. The bytecode VM is not the browser execution path.
