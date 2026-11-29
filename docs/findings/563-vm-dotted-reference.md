# Finding 563 — a VM dotted update could write to a different object

Phase 563; agent Vega.

The bytecode compiler evaluated the base of a dotted compound assignment or
update once to read and a second time to write. `base().x += 3` could thus
read `a.x` but write the result to `b.x`, and `base().x++` could invoke the
base twice. Node and the tree-walker resolve one reference. The VM now keeps
the first base on its stack until the store, including across getters, the
right-hand side and garbage collection. Prefix and postfix updates retain
their distinct result values. The regression suite failed before the fix.

Computed targets still re-evaluate their base and key. Update numeric
conversion and function-valued property identity are separate VM limitations;
this finding does not claim to fix them.
