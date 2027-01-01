# The refused `delete` and its message are done since Phase 123

**The refused `delete` and its message are done since Phase 123** (`docs/phases/123-a-strict-delete-refuses.md`, finding 128): a property that is not configurable — and an array's `length`, which `[[Delete]]` used to answer `true` for — answers `false` in sloppy code and is a `TypeError` in strict code with V8's words; `delete name` is answered (a `var` `false`, a configurable global property removed, an unresolvable name `true`, `this` `true`) and is the language's early `SyntaxError` in strict code.

**One consequence stays open:** an index of an array defined through a descriptor keeps no attributes, so deleting one does not throw (the row above) — the array half of this row was closed by Phase 249 and Phase 265. ~~`arguments`' prototype is `Array.prototype`, so its message says `#<Array>`~~ **Fixed in Phase 289** ([`docs/phases/289-arguments-is-an-object.md`](docs/phases/289-arguments-is-an-object.md), [finding 360](docs/findings/294-an-arguments-object-was-an-array.md)): an arguments object is an ordinary object with `%Object.prototype%` and its own `@@iterator` — the same function object as `%Array.prototype.values%` (§10.4.4.7) — so `[...arguments]` and `for…of` keep working. Moving the prototype alone broke 75 test262 cases; the standard had a second half. ~~**Still open there:** `callee` (§10.4.4.6) is `undefined` and not own, and mapped arguments (§10.4.4.2) are not modelled~~ **Both done in Phase 372** ([`docs/phases/372-arguments-is-an-object.md`](docs/phases/372-arguments-is-an-object.md), [finding 372](docs/findings/372-arguments-was-a-copy.md)): a sloppy function's `arguments` is a **mapped** arguments exotic object — one binding per simple parameter, resolved by name in the call's environment, so `arguments[0] = 42` reaches `a` and `a = 99` reaches `arguments[0]`, while a strict function's stay separate — and `callee` is an own non-enumerable `Writable\|Configurable` property holding the function, which strict code still does not have. Two things worth keeping: the `base[number]` fast path in `eval_arguments` answered the element **without** calling `get_property`, so an exotic was never consulted on a read (it now requires `!base.object_val->exotic`); and **Node does not follow §10.6 step 5.b.i** — `{value: 5}` writes the value into the parameter and *keeps* the mapping, where the spec's SameValue rule unmaps it. Only `{writable: false}` and an accessor descriptor unmap. Same-tree test262 15,147 → 15,149, 0 lost; `make test` 442

## Files

`src/js/JsEval.cpp` (`case JsTokenType::Delete`)

## Described in

[`docs/phases/108-an-accessor-on-an-array-index.md`](docs/phases/108-an-accessor-on-an-array-index.md), section 4, where it was met

## Note

Found while checking `pop` of an accessor that is not configurable, which does throw. Whether the code is strict is known where the operator is evaluated

From the row of `AGENTS.md`, moved into this file by the landing session on 18 December 2026: a string's characters were not refused at all, an array helper named "object", and `defineProperty` past a read-only length said a sentence no engine says
