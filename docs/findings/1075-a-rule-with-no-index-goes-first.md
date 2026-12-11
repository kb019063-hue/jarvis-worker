# Finding 1075 — a rule inserted with no index goes first

`insertRule` with no index appended the new rule after the last one. CSSOM gives
the index a default of 0, and both references put the rule first. Phase 1075
changes that default. Nothing else about `insertRule` is changed here: the
`@import`, `@namespace` and `@layer` statements and the refusal of `@supports`
stay open in task 947, because a sheet's `cssRules` cannot yet hold those
rules.
