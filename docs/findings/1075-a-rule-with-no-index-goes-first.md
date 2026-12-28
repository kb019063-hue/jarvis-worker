# Finding 1075 — a rule inserted with no index goes first

`insertRule` with no index appended the new rule after the last one. CSSOM gives
the index a default of 0, and both references put the rule first. Phase 1075
changes that default. Nothing else about `insertRule` is changed here: the
`@import`, `@namespace` and `@layer` statements and the refusal of `@supports`
stay open in task 947, because a sheet's `cssRules` cannot yet hold those
rules.

The default is not the same for an `@import`: with no index, an `@import` keeps
the end of the sheet. The engine does not store `@import` or `@layer` statements,
so at index 0 it could not refuse the ones the browser refuses in front of an
`@layer` statement; the Lander's page found two lines lost that way. The bridge
is written in the phase doc, and it goes when task 947 stores the statements.
