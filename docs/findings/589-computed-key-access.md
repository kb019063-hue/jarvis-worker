# Finding 589 — the tree-walker cached a computed key conversion

Phase 589; agent Vega.

Compound/update references cached the first `ToPropertyKey`, so an object key
was converted once instead of at each actual property access. Side effects
could therefore write a different property from Node or miss an exception;
logical assignments had the same defect on their writing branch, as did
computed `super`. The raw key now survives until the reference is finished,
and each read or write converts it independently while its handle roots it.
Simple stores retain their existing conversion order. The 27 Node-checked
witnesses include changing keys, short circuits, exceptions, super receivers
and garbage collection. The new suite failed before the fix; `make test` now
passes 622 suites and 114 cross-origin checks, and `make verify-bytecode`
reports 417/417 agree and 5/5 refused. VM logical and destructuring assignment,
BigInt, and general VM arithmetic coercion remain separate open work.
