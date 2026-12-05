# `set` writes as it reads, and a primitive is a source

**Finding 802.** `%TypedArray%.prototype.set` got its array-like source wrong
in two ways that a test262 directory showed as one cluster of failures.

## 1. Collect-then-write is not the same as read-then-write

The spec's array-like path (§23.2.1.6) is a loop: read `Pk`, `ToNumber` it,
write it to the target, next. The observable difference is only visible when
something runs between the steps, which test262 arranges on purpose:

```
var obj = { length: 4, 0: 42, 1: 43, 3: 44 };   // "2" is a getter that throws
t = new Int8Array([1,2,3,4]); t.set(obj)
  Node:   42,43,3,4   (the writes before the throw are kept)
  before: 1,2,3,4     (the whole source was collected first, so nothing was written)
```

The same loop with a getter on index *k* that reads `sample.join()` shows the
target as `0,42,43,0,0` at the third read in Node, and as all zeros before the
set began in the engine.

The fix is the loop itself. The typed-array path stays collect-then-write,
because the spec's §23.2.1.5 requires it when the two views share a buffer; the
overlap case `a.set(a.subarray(0,3), 2)` gives `1,2,1,2,3` only with the
collected copy.

## 2. ToObject is applied to the source

§23.2.3.24 step 3 is `ToObject(source)`, which is the step the engine skipped
by refusing non-objects. A string is therefore an indexable source, and a
number or a boolean is an object with no elements and no `length`, so it sets
nothing and does not throw. The test262 cases `array-arg-primitive-toobject.js`
and the `*-tonumber-value*` cases were failing on this, along with the error
ordering in the first point.

## What was not changed

The two cluster-level observations were not the same bug: the collect-then-write
ordering is an engine choice that happens to match Node in the typed-array path
and is wrong in the array-like path. Only the array-like path changed.

Node agrees with the spec on every case in the suite; there is no Node-vs-spec
conflict here, unlike Phase 795's `from`.
