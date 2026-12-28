# The constructors that skipped their own protocol

**Finding 914.** `new WeakMap(iterable)` and `new WeakSet(iterable)` treated
the iterable as data to absorb rather than as a protocol to run. The old code
walked the entries and wrote native storage directly:

```cpp
// before: no adder is ever read, no override can ever run
for (entry : iterable) {
    require_object_key(entry[0]);   // before entry[1] is even read
    storage->set(entry[0], entry[1]);
}
return fresh_object;                // new.target's object is dropped
```

Four spec steps were missing at once. The constructor never `Get`s `"set"` /
`"add"` from the new instance, so a subclass or prototype override is silently
ignored — `Reflect.construct(WeakMap, [[[k, 7]]], Alt)` ran the override zero
times. It never checks `IsCallable` before `GetIterator`, so a `null` adder on
an object with a throwing `@@iterator` getter threw the *iterator's* error
instead of the `TypeError` the order of operations demands. It validated the
key before reading entry `"1"`, so `['primitive-key', <throwing getter>]`
threw a key error instead of the getter's error. And it returned its own fresh
object, so `class Sub extends WeakMap {}` instances never got the derived
`this` at all. Ten of the sixteen lines where a differential probe against
Node v22.22.3 diverged were these constructors.

**The symbol surprise was a prefix check away.** `Symbol()` keys are stored as
`"@@sym:N"`, `Symbol.for` keys as `"@@for:..."`, and well-known symbols under
their own names — so "any symbol except a registered one" (ES2023
`CanBeHeldWeakly`) is exactly `is_symbol && name doesn't start with "@@for:"`.
The old gate demanded objects, which made even `Symbol.hasInstance` an invalid
weak key. Identity falls out of the stored string for free: two `Symbol('same')`
keys hash differently because their suffixes do.

**Validation order is observable, twice more.** `getOrInsertComputed` used to
look the key up first and check the callback only on a miss — but the eight
non-callable values test262 tries (`1`, `''`, `{}`, `[]`, a fresh `Symbol()`,
…) must throw even for a *present* key, on both Map and WeakMap. And Map must
canonicalise `-0` before anything else, because the callback's own `map.set(0,
...)` write is specified to lose to the computed value. `Map.groupBy` had the
mirror image: it read the callback only when it reached an element, so
`Map.groupBy([], null)` iterated (and returned an empty map) instead of
throwing. In all three cases the fix is the same shape — validate everything
up front, then touch the iterator — and the probe line that pins it is
`iterTouched=0`.

**The descriptor quartet was one flag each.** `js_define_hidden` sets
`Writable | Configurable`, which made every collection `@@toStringTag`
assignable; `js_define_getter` names the function `"size"` where the spec's
`Function name` is `"get size"`; and two iterator methods missed
`mark_not_constructor()`. Each is a one-line correction with a test262 or
`Reflect.construct` witness — the kind of defect that hides because nothing in
ordinary scripts assigns to a tag or constructs an iterator method.

**Measured.** Targeted test262 `built-ins/{Map,Set,WeakMap,WeakSet}`: 735 →
783 of 813, 48 gained and 0 lost; the paired whole-suite run reproduces the
ledger's 37,992 baseline to the test and lands at **38,040 of 47,967 with the
same 48 gains and 0 losses**. A 25-line differential probe prints byte-identical
output under Node v22.22.3 and this build (the `main` baseline diverges on 16
lines). Suite 914 pins the constructor protocol, the weak-key matrix, the
upsert throw-states, `groupBy` validation, the descriptors, and GC tracing of
symbol and object entries, alone and under ASan. What stays open is measured
too: entries whose keys are otherwise unreachable are never collected while
the container lives (2,000 orphaned pairs hold `alive_cells` at 4,591 against
a 590 baseline), because `CollectionData` traces its keys strongly —
`docs/tasks/914-weak-collection-entries-are-held-strongly.md`.

**The rule it leaves.** *A constructor that takes an iterable runs a protocol,
not a loop: Get the adder once, check it before touching the iterator, read
each entry in order, and Call the adder with the instance just built — and any
check the spec puts before the first `next()` is a check a test can observe by
never yielding one.*
