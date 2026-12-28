# Finding 1512: the field was written to the proxy's own cell

Finding 1512, from Phase 1512.

## What was wrong

`DefineField` for a public name is `CreateDataPropertyOrThrow`, and its
whole point is the `[[DefineOwnProperty]]` it performs on the receiver:
that is how a field can be observed, refused, or thrown back by a proxy
standing between the constructor and its `this`. The engine performed
the operation `create_data_property` instead — a helper whose contract
is "write a new own data property into this cell, refusing where
§10.1.9.2 refuses" — and for every receiver Phase 651 measured (fresh,
closed, frozen, sealed) the contract and the standard agree, so the
substitution was invisible.

A proxy receiver made the substitution visible in the worst way. The
helper wrote into the proxy value's own cell map. A proxy answers
`[[Get]]` from its target (or its traps), never from its cell, so the
constructed instance simply did not have its fields: `t.f === undefined`
for a field the initializer had just evaluated. And because nothing had
asked the `defineProperty` trap, a trap that throws, or answers falsish,
or records what it was handed — all behaviour the standard assigns to
the receiver — never happened.

## Where it came from

Phase 651 needed the refusal, and `create_data_property` is where the
engine's refusal logic already lived, so the field write moved there
from `define_property` — a correct move for the receivers that phase
measured, and the comment it left says so: "`create_data_property` is
that operation". It is that operation on an ordinary object. What the
comment did not survive is `[[DefineOwnProperty]]` being an internal
method a proxy can answer for itself: `create_data_property` is not a
dispatch, it is a table write, and a proxy's table is not where its
properties live.

The engine already had the dispatching form — `define_from_descriptor`
routes a proxy to `js_proxy_define_descriptor` and everything else to
the ordinary define — and it is the form `Object.defineProperty` itself
uses. The field write just never joined it, because on the receivers
anyone had probed, joining it changed nothing.

## Why it survived

The failing shape needs three things at once: a class with public
fields, a base (or a `super()` result) that is a proxy, and a read of
the field afterwards. Ordinary field tests never produce a proxy
receiver; proxy tests rarely produce class fields. The two test262
cases that combine them sat in `language/statements/class/elements`,
far from the Object/Proxy directories where the engine's proxy routes
were being audited one by one (Phases 1415, 1451), and in a graded set
that had narrowed to 47 failures the pair read as class-suite trivia
rather than as the definition dispatch missing from one call site.

## What the fix does

`initialize_fields` asks `js_value_is_proxy` once per public field. A
proxy receiver gets `define_from_descriptor` with the full data
descriptor and the throw on: trap asked, trap throw propagated, falsish
trap the proxy TypeError, invariants against the target enforced by the
existing dispatch. Every other receiver keeps `create_data_property`
and Phase 651's refusals, byte for byte.

## Lesson

A helper named for the abstract operation (`create_data_property` for
`CreateDataProperty`) is only the operation where the object answers
ordinarily. The moment an internal method can be answered by a trap,
the helper has to dispatch or be bypassed at the call site — and the
call sites that "already work" are exactly the ones that will not say
so. Field installation joins `Object.defineProperty`, freeze/seal and
`defineProperties` to a proxy destination (Phase 1415) as places that
must ask the receiver, not write its cell.
