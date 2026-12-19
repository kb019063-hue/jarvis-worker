# `Object.values` and `Object.entries` are told a key is still there

**`Object.values` and `Object.entries` are told a key is still there, since Phase 716** ([`docs/phases/716-values-and-entries-ask-each-key.md`](docs/phases/716-values-and-entries-ask-each-key.md), [finding 716](docs/findings/716-the-key-list-was-a-snapshot-and-so-was-the-answer.md)): §20.1.2.22 and §20.1.2.23 answer through §7.3.24, which takes the `[[OwnPropertyKeys]]` list and then, **for each key in turn**, runs `[[GetOwnProperty]]` and reads the value. The list is a snapshot; the descriptor is not, and the read is precisely where a getter can change what is left of the list. The engine took the list and then read every key of it without asking again, so:

```
Object.entries({ a: 'A', get b() { delete this.c; return 'B'; }, c: 'C' })
// Node:   [["a","A"],["b","B"]]
// engine: [["a","A"],["b","B"],["c",null]]     <- `null` is the read of a property that was gone
```

The same for a getter that makes a later key non-enumerable (reported anyway), for an array whose getter shrinks its own `length` (`[["0","z"],["1",null],["2",null]]`), and for any other mutation of a key not yet reached. One helper, `enumerable_own_properties`, now checks each key's descriptor before its read and is what both methods go through. What must not move, and does not: a getter that makes a later key non-configurable but still enumerable leaves it in (§7.3.24 asks `enumerable`); a getter that adds a key adds nothing (the list was taken); `Object.keys` reads no value at all, so no getter moves it; a symbol key is never one of the pairs.

**And a `dataset` had no descriptors at all**, found by the same phase when the DOM
corpus went 678 → 677: `Object.entries(element.dataset)` was `[]` while
`Object.keys` listed five names, because a `DOMStringMap` reports keys through a
hook and `descriptor_for` had nothing to say about any of them.
`DatasetState::computed_property` now describes them (writable, enumerable,
configurable), as `classList` and `NamedNodeMap` already did.

**Still open:** `Object.keys` is not this defect and was not changed — its five remaining test262 failures need `Proxy`, and the three `Object.keys` trap tests in that directory are the same gap. `Object.fromEntries` (`evaluation-order.js`, `uses-define-semantics.js`) fails for its own reasons, not for this one, and is untouched. A `Proxy` receiver would let a `[[GetOwnProperty]]` answer differently on two asks; there is no `Proxy` to answer, so the invariant that a key cannot vanish *between* the descriptor and the read is untestable here.

## Files

`src/js/BuiltinsObject.cpp` (`enumerable_own_properties`, `Object.values`, `Object.entries`), `src/js/DomCollectionBindings.cpp` (`DatasetState::computed_property`), `tests/suites/716-object-values-and-entries-ask-each-keys-descriptor.cpp`

## Described in

ECMA-262 §20.1.2.22, §20.1.2.23, §7.3.24 and its Note naming `EnumerableOwnProperties`, §10.1.8 `[[GetOwnProperty]]`; `tests/suites/716-object-values-and-entries-ask-each-keys-descriptor.cpp`

## Note

**A key list is a snapshot; the answer is not.** Taking the keys and then reading them is a five-line loop that looks like the spec and is not: the spec re-asks about every key, because between the two the script has run.

## Struck in Phase 1225

`make verify-done-rows` asks this row's question of the engine — `[1] [["a",1]]` — a getter that deletes a later key takes that key out of the walk — and that is
Node v22.22.3's answer. The row of `AGENTS.md` is struck through ([phase](../phases/1225-rows-done-again.md), [finding](../findings/1225-rows-done-again.md)).
