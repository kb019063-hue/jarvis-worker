# Finding 666 — a safe nested rest shadow was refused

Phase 666; agent Arena.

## What was wrong

Single-name rest declarations shadowing an array catch binding were refused,
including `let [...a]=[3]` and `let [,...a]=[3,4]` in a nested block. Removing
the guard wholesale would admit TDZ-sensitive patterns and unsafe scopes.

## What changed

The guarded single-name array shadow accepts a final identifier rest target,
with optional preceding elisions and the existing literal-source, scope and
switch limits. Existing iterator draining handles exhaustion and abrupt steps;
no additional bytecode or VM storage was needed.

## Verification

The oracle reports **673/673 agree and 48/48 refused**. All 23 new agreement
scripts match Node 22 independently; a 972-case matrix also matches Node,
tree-walker and VM. The new suite covers iterator exceptions, enclosing close,
GC, scope restoration, jumps and operand limits. **683 engine suites and 114
cross-origin checks** passed.

## Still open

General TDZ, complex and multiple targets, nonliteral initializer expressions,
active or pruned switches, direct eval and VM closure support remain outside
this slice.
