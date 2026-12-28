# Finding 629: Reflected array indices went through assignment

The plain-array shortcut in `define_parsed_descriptor` called
`set_property`. An inherited setter could therefore run during
`Reflect.defineProperty`, and an inherited getter or readonly data property
could prevent creation of the own property. A descriptor containing all
three true flags but no value returned success without creating anything.

The shortcut also ran before sealed/frozen validation. It accepted forbidden
reconfigurations while the fallback rejected valid sealed/frozen no-ops.
The fallback could change hole/storage state before validation, and did not
recognize map-only sparse descriptors as existing. Readonly length refusal
unconditionally threw even for Reflect's false-returning operation.

Real array indices now have a native descriptor path which snapshots their
current own descriptor, validates it, normalizes missing fields (preserve on
existing properties, default on new properties or type conversions), and
only then updates storage and length. It shares the existing Array
CreateDataProperty writer when the normalized descriptor has all three
true flags. Other descriptors use map storage, with bounded nearby dense
hole coverage; huge accessors no longer require allocating the entire gap.
Arguments keep their existing host mapping; array `length` definitions keep
their existing separate algorithm.

Sparse explicit descriptors exposed a necessary consumer fix: array Set
previously consulted them only inside the dense vector. Its guard now also
consults the map beyond dense storage, preserving setter and writable
semantics without materializing arbitrarily large holes. No other Set or
internal-slot behavior changes.

The independent Node v22.22.3 oracle passes 472 checks; the saved base fails
72. The focused plain suite passes. Paired test262 across Object.defineProperty,
Object.defineProperties, Reflect.defineProperty, Array and JSON remains
4,842/5,024 with zero gains/losses. The corpus does not cover this defect's
specific shapes; no floors or expected results were changed.

See [Phase 629](../phases/629-array-reflection-defines-own-indices.md) for
pinned specification references, reproduction, sanitizer and broader gates.
