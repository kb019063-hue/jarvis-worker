# `map` and `filter` make their result through `@@species`

**Finding 842.** The typed-array methods that make a new array do not all work
the same way. The standard says each one makes its result through the
species constructor; the engine's `map` and `filter` did not ask for it.

## The shortcut that hid it

The engine gave `map` and `filter` a result with the receiver's own prototype:

```cpp
JsObject* receiver_proto(data) { return current_this().object_val->prototype; }
return copy_like(*data, values, receiver_proto(data));
```

For a subclass that is the right answer, by accident. `class S extends
Uint8Array {}` gives `S.prototype` as the receiver's prototype, so
`new S([1,2]).map(f) instanceof S` came out true, and the case looked fine.
What the shortcut skipped was the step that reads `constructor` and then
`@@species`. So a receiver whose species says something else was ignored, and
the species getter, which Node calls once, was never called.

## What Node does, and what the test262 cases check

```
a.constructor = {}; Object.defineProperty(a.constructor, Symbol.species, {get(){ n++; return Float64Array }})
a.map(x => x + 0.5)       // Node: Float64Array with 1.5, 2.5; n === 1
```

The ordering is part of it. `map` makes the result before its first callback,
with the length, and stores each value as the mapper returns it; a mapper that
resizes the result's buffer therefore sees the result as it is at that moment.
`filter` makes the result after every callback, with the count of kept values.
Node reproduces both orders. Using the receiver's prototype, as the engine did,
gets neither.

## The part that is not a species bug

`slice`, `subarray`, `toSorted`, `toReversed` and `with` also answer with the
receiver's prototype in this engine. `toSorted`, `toReversed` and `with` do not
take the species at all in the standard, so the shortcut is correct for them
and not a finding. `slice` and `subarray` do, and they are the next candidates;
they are not in this phase.
