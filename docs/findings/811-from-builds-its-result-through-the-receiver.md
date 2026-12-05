# `from` makes its result through the receiver, and `%TypedArray%` is a function

**Finding 811.** Two things, one of them an engine-wide trap.

## 1. The receiver was never called

§23.2.2.1 step 8 says the result is `TypedArrayCreateFromConstructor(C, « len »)`:
the receiver is called as a constructor, and whatever it returns is the result.
Step 12 then maps each element and `Set`s it into that object. Phase 795 had
read the element type from `this` and built the view itself, which made every
one of the following give the wrong answer:

```
Int32Array.from.call(function () { return target; }, [0, 1, 2], mapper)
  Node:   target              (the constructor's object)
  before: TypeError "not a typed array constructor"

Int8Array.from.call(function () { return {}; }, [1])
  Node:   TypeError           (the result must be a typed array)
  before: [1]                 (the engine ignored what the receiver returned)
```

The three `*-mapper-makes-result-out-of-bounds.js` cases are the sharp end of it.
Their mapper shrinks the buffer that the constructor's result shares, at
element 1. The standard maps element 0 into an object that exists, then writes
element 1 into a view that is now one element long. The engine had no such
object to shrink.

## 2. `%TypedArray%` was an object, not a function

The first attempt at this fix failed in an odd place: `TypedArray.from` was
refused as "not a constructor" by `js_is_constructor`, and `new` on the same
value gave the same complaint. Reading the value showed `typeof` is `"object"`
for `Object.getPrototypeOf(Int8Array)`, which is a bug the engine had all along.

The cause is in the setup of the nine constructors. They link their prototype
to `%TypedArray%` through `realm().typed_array_ctor_cell`, a heap cell. That cell
was made with `constructor.function_cell()`, which does not record the function
in the cell. `JsIntrinsics`-style prototype reads go through
`JsValue::make_object`, which hands back the function only if the cell has its
function value. Without it, the prototype read is a plain object.

`as_prototype()` is the same link and also records the function value. It is the
call the rest of the engine uses for a prototype link, and `function_cell()` is
for the cases that do not need one. One word changed.

The finding is worth keeping because the symptom looked like a constructor
problem and was a representation problem. Anything that makes a native function
into a cell without recording its value gives the same result: a function whose
`typeof` says `object` and which the IsConstructor check refuses.

## What is still open

Nothing in `from` or `of`. The three `from` cases left need
`$262.detachArrayBuffer`, which the runner does not provide.
