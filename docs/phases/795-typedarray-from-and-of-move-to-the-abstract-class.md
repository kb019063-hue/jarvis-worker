# `%TypedArray%.from` and `.of` move to the abstract class

**Phase 795, finding 795.** ECMA-262 puts `from` (§23.2.2.1) and `of`
(§23.2.2.2) on the `%TypedArray%` intrinsic object — the abstract class every
concrete constructor inherits from — and this engine had them on each of the
nine constructors instead. The reachable consequence was that `%TypedArray%`
did not have them at all:

```
Object.getOwnPropertyNames(Object.getPrototypeOf(Int8Array))
  Node:   ["length","name","prototype","of","from"]
  engine: ["length","name","prototype"]
Int8Array[Symbol.species]      // fine (Phase 775)
TypedArray.from([1,2,3])       // TypeError: from is not a function
```

`built-ins/TypedArray/from` and `.../of` reach the method as
`TypedArray.from`, where `TypedArray` is the harness's
`Object.getPrototypeOf(Int8Array)`. Seventeen of that directory's 21 cases failed
on the absence alone; the directory stood at **4 of 21** and is **15 of 21**
after this phase.

## What the move needed

The two methods are now built once, on `%TypedArray%`, and the element type
comes from the **receiver** rather than from a captured `type`:

```
Int8Array.from([1,2,3])        // the receiver is Int8Array
Float64Array.from([1,2,3])     // the same function object, a different view
class Sub extends Uint8Array {}
Sub.from([1,2,3])              // Sub — this's prototype, per §23.2.1.3
```

`@@typedarray-kind`, the number the engine already keeps on each constructor to
identify its element type, is what §23.2.1.3 calls `[[TypedArrayName]]`. The
result's prototype is `this.prototype`, which is the subclass's when the
receiver is a subclass and the intrinsic when it is not.

Both are installed with `js_make_method`, not `js_make_native`: §10.2.4 gives a
built-in method `[[Call]]` and no `[[Construct]]`, so `new TypedArray.from([])`
is a TypeError and `isConstructor` is false — a bare native is a constructor by
default on this engine. `from` takes `length` 1 and `of` takes 0, both with §17's
`{ writable: true, enumerable: false, configurable: true }`.

## The step order, which was half the bug

`from` is now three passes and each one is observable: collect every element,
then convert, then construct. The engine's first version of this got the first
order wrong — it checked the receiver before reading the source — and six
`built-ins/TypedArray/from/*-error.js` cases failed on it:

```
TypedArray.from({ [Symbol.iterator]() { return { next() { throw new Error('x') } } } })
  Node:   Error: x
  before: TypeError: TypedArray.from called on a value that is not a typed array constructor
```

§23.2.2.1 step 5 reads the source and step 6a collects it, *before* step 6c
constructs anything. Only an iterable that read cleanly reaches the
abstract-class refusal, which is `%TypedArray%`'s own body throwing. Moving the
receiver read after the collection fixed all six.

## Verified

```
python3 tools/conformance/run_test262.py --binary build/litebird built-ins/TypedArray/from
  litebird   15 pass (71.4%)        # 4 of 21 before
python3 tools/conformance/run_test262.py --binary build/litebird built-ins/TypedArray
  litebird   728 pass (50.1%)       # 713 of 1,453 before
make js-conformance   1154/1158     # unchanged
make dom-conformance  678/678       # unchanged
make test             All 796 engine test suites passed
```

The whole suite, measured against a base binary built from the same tree
without this change: **37,880 → 37,907**, and a per-test diff of the two runs
shows **+27 gained, 0 lost**. The 27 are the 15 `from/` cases, 4 `of/` cases,
and 8 in `built-ins/TypedArrayConstructors/from|of` that this change also fixed
without being aimed at them (`inherited.js`, `this-is-not-constructor.js`,
`custom-ctor.js`, …).

`tests/suites/795-typedarray-from-and-of-live-on-the-abstract-class.cpp`
asserts where the two methods live, the property shapes, that the function
objects are shared, that the receiver decides the element type, that a subclass
stays a subclass, that neither is constructible, the collection-before-
conversion order, the iterable-error order, the mapper's `thisArg`, and the
array-like fallback.

## What is still open

Six cases remain in `built-ins/TypedArray/from`: three need the `$262` harness
object (`from-*-mapper-detaches-result.js`), and three
(`from-*-mapper-makes-result-out-of-bounds.js`) need `ArrayBuffer.prototype.resize`
combined with `from`, which is its own piece of work. The rest of
`built-ins/TypedArray` is led by `prototype/set` (71 of 110), `slice`, `filter`,
`map` and `subarray`, and by BigInt (278 cases name `BigInt64Array`).
