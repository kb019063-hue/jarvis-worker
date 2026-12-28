# `%TypedArray%.from` and `.of` construct their result before they map into it

**Phase 811, finding 811.** `from` and `of` (§23.2.2.1, §23.2.2.2) make their
result by calling the receiver as a constructor, and only then map each element
into that object. The engine built its own view from the mapped values and never
called the receiver. Three visible results:

1. A custom constructor is ignored. `Int32Array.from.call(function () { return
   target; }, values, mapper)` was refused with "not a typed array constructor",
   where the standard returns `target`.
2. A mapper that resizes the buffer the result shares could not be seen. The
   result exists before the first mapping in the standard, so the three
   `built-ins/TypedArray/from/*-mapper-makes-result-out-of-bounds.js` cases are
   about the order, not about the resize itself.
3. `%TypedArray%` was not a function. `typeof Object.getPrototypeOf(Int8Array)`
   was `"object"`, `new` on it said "is not a constructor", and `TypedArray.from`
   was refused for the same reason before it reached any of the above.

## The change

`src/js/TypedArray.cpp`:

- `from` checks IsConstructor on the receiver first (§23.2.2.1 step 2), then
  reads the source. For an iterable it collects every element first, then makes
  the result with `new C(len)`, then maps and stores each element. For an
  array-like it reads the length, makes the result, then reads, maps and stores
  each element in turn.
- `of` does the same with the argument count.
- `typed_array_create_from_constructor` is `Construct(C, « len »)` followed by
  the three checks of §23.2.4.2: the result is a typed array, it is in bounds,
  and it is at least `len` long. Otherwise a TypeError.
- `typed_array_set_index` is the §10.4.5.5 store: ToNumber first, whatever the
  index, then a write only if the index is valid at that moment.
- The three receiver helpers that only `from`/`of` used are removed. The element
  type is no longer read from `this`; the constructor makes the result, and the
  result's type is what it is.
- `typed_array_ctor_cell` is set with `as_prototype()` rather than
  `function_cell()`. The second records the function in the cell, which the first
  did not, so `make_object` on the constructor's prototype link returned a plain
  object. That is the whole reason `%TypedArray%` was an object.

## What it measures

| Scope | Before | After |
|---|---|---|
| `built-ins/TypedArray/from` | 15 of 21 | 18 of 21 |
| `built-ins/TypedArray/of` | 8 of 8 | 8 of 8 |
| `built-ins/TypedArray` | 734 of 1,453 | 739 of 1,453 |
| whole suite (`built-ins language annexB`) | 37,913 | 37,923 |

A per-test diff against a base binary built from the same tree, with only the
`TypedArray.cpp` change reverted, shows **10 gained and 0 lost**:

- 3 in `TypedArray/from` (the out-of-bounds mapper cases);
- 3 in `TypedArrayConstructors/of` (`custom-ctor`, `custom-ctor-returns-other-instance`,
  `new-instance-using-custom-ctor`);
- 2 in `TypedArrayConstructors/from`;
- 1 in `TypedArray/of` (`resized-with-out-of-bounds-and-in-bounds-indices`);
- 1 in `TypedArray/prototype` (`constructor.js`), which is the `%TypedArray%`
  function now being a function.

The three `from` cases that still fail need `$262.detachArrayBuffer`, which the
harness does not provide here, and are not part of this phase.

## Checked against Node

Twenty-one probes, covering the constructor and getter and mapper call order,
the iterator order, custom constructors (wrong kind, too short, too long), the
subclass, the array-like source, the `typeof` and `new` on `%TypedArray%`, and
an unbound `from`, produce output identical to Node v22.

The suite is `tests/suites/811-typedarray-from-constructs-before-it-maps.cpp`.
