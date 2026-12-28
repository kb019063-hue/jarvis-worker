# Finding 1347: BigInt64Array and BigUint64Array were absent

`ArrayBuffer`, `DataView`'s 64-bit BigInt accessors, and all nine numeric
typed arrays (`Int8Array` through `Float64Array`) existed, and `BigInt` was
implemented, but `BigInt64Array` and `BigUint64Array` remained undefined. Any
test or page constructing or inspecting them failed immediately with
`ReferenceError`, masking downstream `%TypedArray%` and structured-clone gaps:

- `%TypedArray%` element helpers, exotic traps, `construct_view`, `set`, `slice`,
  `fill`, `copyWithin`, `indexOf`/`lastIndexOf`/`includes`, `join`, `filter`,
  `sort`/`toSorted`/`toReversed`/`with`, and iterators converted elements through
  `double`, losing precision past 2^53 and calling `ToNumber` instead of `ToBigInt`.
- Structured-clone deserialization in `src/js/JsOps.cpp` rejected `node.aux > 7`
  (covering `Float64`, `BigInt64`, and `BigUint64`), and
  `Crypto.getRandomValues` omitted 64-bit integer typed arrays.

Phase 1347 implements both constructors, shared BigInt element conversions, and
those clone and Web Crypto paths; see [the phase write-up](../phases/1347-bigint64array-and-biguint64array.md).
