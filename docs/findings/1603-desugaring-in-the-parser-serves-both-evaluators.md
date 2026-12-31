# Finding 1603 — desugaring in the parser serves both evaluators

**Finding 1603, Phase 1603.** This engine evaluates scripts two ways —
the tree-walker and the bytecode VM — and class members are consumed by
both. An auto-accessor field therefore had three possible homes for its
semantics: implement it twice (once per evaluator), implement it in one
and hope, or desugar it in the parser into members both already
understand. The third is what shipped: `accessor x = init` becomes a
private field carrying `init` plus a synthesized `get x`/`set x` pair
over a minted private name, all at the element's own position. The
backing initializer cannot drift out of field order, the accessors
cannot drift out of definition order, and neither evaluator changed.

The minted name is `#\x01accessor<n>`: the `\x01` is not an identifier
character, so no source private name can spell it and collide with a
user's `#x`. It is registered in the class's private scope like any
written private field, so duplicate checks and brand minting treat it
ordinarily. The one deliberate deviation: a computed key is evaluated
once per half (getter, setter) where the proposal evaluates it once for
the element — a side-effecting computed key is the only observable
difference, and no test at the pinned commit asks it.

The modifier-versus-name question is the same shape as `async` and
`get`/`set` (Phase 1510): `accessor` is a modifier only when a
ClassElementName can follow on the same line. `accessor;`,
`accessor = 5;` and `accessor() {}` keep it a name; a line terminator
after it ends a field named `accessor` by ASI, with the next line a
separate element.

Measured on base `786f5e2`: the two `grammar-field-accessor` files
gained, none lost (15,667 → 15,669 of 15,686 at the pinned commit).
Decades of engine practice say the same thing in reverse: syntax that
desugars early is syntax both execution paths get right for free.
