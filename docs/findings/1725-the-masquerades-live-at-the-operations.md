# Finding 1725 — the masquerades live at the operations, not the type

**Finding 1725, Phase 1725.** [[IsHTMLDDA]] looks like a type-level
oddity — "typeof says undefined but it is callable" — and modelling
it as one (a new JsType, say) would have meant teaching every
switch in the engine about it, including the ones that must *not*
treat it as undefined. The specification does not do that either:
it is an ordinary callable object with a slot, and the disguises
are attached to three operations that name the slot individually —
TypeofMasquerade in typeof, ToBoolean, and one step of IsEquality
Comparison. `===` and SameValue never mention it. So the right
implementation is a flag on an ordinary native function, checked
at exactly those three operations, and Phase 1725 does that and
nothing more.

Two corollaries were worth recording. First, the flag's home: the
value's shared `Extra` payload, beside `not_constructor` — the
precedent the header already sets for marks on cell-less natives.
A cell flag would have forced a function cell into existence for
an object that otherwise never needs one, and grown `JsObject`
for a property one object in the process has. Second, the call
returns **null**, not undefined. That is the single most-quoted
sentence in the failing files ("it's specified to return `null`
under these conditions") and the easiest to get wrong from
memory; every String-prototype file in the cluster asserts the
null that `Call` hands back. A fake in the runner's prelude could
have reproduced the call, but not the identity with
`document.all`, nor the cross-realm `==` — the exotic belongs to
the engine, and the hook merely exposes it.
