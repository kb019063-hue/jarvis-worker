# Finding 1416: the built-ins bypassed the traps — the Proxy landed outside them

**Date:** 2026-12-23
**Phase:** [`1416`](../phases/1416-the-proxy-follow-through-the-built-ins-answer-through-the-traps.md)

Phase 1323 was measured on `built-ins/Proxy` — 308 of 310 — and the number
said done. It was done for the directory it named. The Proxy's traps answer
the internal methods; the standard then hands those same internal methods to
the built-ins, and the built-ins had stopped listening years before the
Proxy existed. The tell was visible in the landed phase's own numbers and
nobody had read it as one: `built-ins/JSON` failed 12 tests whose names say
proxy (`value-array-proxy`, `replacer-array-proxy`), `built-ins/Array`
failed 11 (`create-proxy`, `proxy-access-count`, `proxy-revoked`), and the
survey for this phase ran the six directories' suites against a fresh binary
to collect them in one place.

The gap has a shape worth naming: **every bypass is a fast path that answers
a question the storage can answer faster than the MOP can.** `is_array()`
reads a bit; `array_elements` reads a vector; `obj->prototype` reads a
pointer. Each is exact for the object the engine made and wrong for the
object the script made — and the standard phrases the questions in the
MOP's language precisely so the two stay interchangeable:

- `IsArray` is **not** a bit read: §7.2.2 unwraps proxies recursively, and
  the revoked handler at any depth is a `null` the standard reads and
  refuses. Routing the bit through the unwrap made eleven Array tests and a
  JSON reviver walk flip at once.
- `LengthOfArrayLike` + `Get` per place is **not** the elements vector:
  JSON's serializer and reviver walk, and `flat`/`flatMap`'s per-index
  Has-then-Get, are the same walk the spec numbers, and a trap log checks
  the order (`length`, then `constructor` for the species, then the places)
  — the species create must exist **before** the first read.
- `GetFunctionRealm` and `OrdinaryHasInstance` walk **slots, not pointers**:
  the handler slot is read before the target, and the prototype chain steps
  `[[GetPrototypeOf]]`, so a revoked proxy or a throwing trap answers the
  question instead of the target.
- `ArraySpeciesCreate` asks **`? IsArray(original)` first** — not "is this
  the engine's array" — and a proxy of an array consults its species
  through the get trap, two levels deep if the wrapping is two levels deep.

The other lesson is about the *absent* half of the same gap. The construct
path dropped the implicit new.target — `new proxyOfFn()` built its instance
from the **target's** prototype without running the proxy's get trap, and
`new f()` of a proxy revoked in its own get trap answered `undefined`
instead of throwing, because the realm question that reads the `null`
handler was never reached. A trap log written from Node v22.22.3 found both
in one afternoon; the corpus had no test for the first until
`base-ctor-revoked-proxy` pinned the second.

Measured: +24 test262 in the seven touched directories, 0 lost; `language/`
±0, so the rewiring moved nothing else; the suite pins the walks with trap
logs and survives eleven of thirteen hand mutations, the two survivors being
redundancies the mutation run itself exposed (a proxy's `own_keys` already
answers the enumerable list through its descriptor asks, and
`prototype_object` already dispatches `[[GetPrototypeOf]]`).
