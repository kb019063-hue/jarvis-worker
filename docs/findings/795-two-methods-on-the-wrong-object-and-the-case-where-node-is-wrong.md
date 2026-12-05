# Where `from` lives, and the case where Node is the one that is wrong

**Finding 795.** Two things, and the second is the reason to write this down.

## 1. Two methods on the wrong object

`%TypedArray%` is the abstract class the nine typed-array constructors inherit
from, and ECMA-262 puts `from` and `of` on it, not on them. This engine made
both per-constructor:

```cpp
// src/js/TypedArray.cpp, install_one(), before this phase — once per element type
constructor.define_property("from", js_make_native("from", 1, [type](Args args) { ... }), 0);
constructor.define_property("of",   js_make_native("of",   0, [type](Args args) { ... }), 0);
```

Each one closed over its own `type`, so `Int8Array.from` and `Uint8Array.from`
were nine distinct function objects, and `%TypedArray%` — the object
`Object.getPrototypeOf(Int8Array)` returns, and the one test262 calls
`TypedArray` — had neither:

```
Object.getPrototypeOf(Int8Array).from    // Node: function   engine: undefined
Int8Array.from === Uint8Array.from       // Node: true       engine: false
```

Seventeen of `built-ins/TypedArray/from`'s 21 cases failed with "from is not a
function". The fix is the same shape Phase 775 used for `[@@species]`: install
once on the abstract class, and let the receiver say which view to make.

A detail worth keeping: the first attempt installed them with
`js_define_hidden(constructor.object_val.get(), ...)` and **segfaulted on any
typed-array access**. A native function on this engine has no heap cell until
`function_cell()` makes one, which `install_typed_array_prototype` does at its
last line — `object_val` is null before that. `define_property`, which works
through the property table, is the interface that is safe there.

## 2. `iterated-array-changed-by-tonumber.js`: the engine is right and Node is wrong

`built-ins/TypedArray/from/iterated-array-changed-by-tonumber.js`:

```js
let values = [0, {
  valueOf() {
    // Removes all array elements. Caller must have saved all elements.
    values.length = 0;
    return 100;
  }
}, 2];
let ta = Int32Array.from(values);
assert.sameValue(ta.length, 3);
assert.sameValue(ta[0], 0);
assert.sameValue(ta[1], 100);
assert.sameValue(ta[2], 2);        // <-- the one that matters
```

§23.2.2.1 step 6a is `Let values be ? IteratorToList(?)`, step 6b is
`Let len be the number of elements in values`, and only step 6e converts.
Everything is collected before anything is converted, so the `valueOf` that
empties the array cannot remove the third element from the list `from` already
holds: `ta[2]` is `ToNumber(2)`, which is `2`.

**Node v22.22.3 answers `0`.** Its `from` reads elements as it converts instead
of collecting first. Its own array iterator, driven by hand over the same array,
collects the `2` correctly — so the two halves of Node disagree with each
other, and the test262 case is the half that matches the standard.

This matters because the working rule in this repository is "generate the
expected value from Node, never derive it by hand" — the rule is right nearly
always and it was right three phases running. Here it would have been wrong:
following Node would have made a conformant engine return `0` and *broken* a
test262 case that passed. The suite file for this phase says in its comment
which of its assertions is the spec's and not Node's, so the next person does
not "fix" it back.

The general form: an engine is an oracle for what the standard means only where
the standard is ambiguous or the engine is known good. When a test262 case and
Node disagree, the test's own quoted algorithm text decides, and here it decides
against Node.
