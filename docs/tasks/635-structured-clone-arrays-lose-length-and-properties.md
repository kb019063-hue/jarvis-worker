# Same-agent structuredClone arrays lose length and own properties

**Still open:** the same-agent `structuredClone` implementation in
`BuiltinsObject.cpp` copies the dense `array_elements` vector and returns
without serializing enumerable named properties or the full logical length.
For `a = new Array(4); a[1]=undefined; a[2]=7; a.self=a`, Litebird answers
`3`, keys `1,2`, and `clone.self === clone` false; Node answers `4`, keys
`1,2,self`, and true. Accessor indices and sparse lengths need the same
own-key, descriptor, side-effect and graph-cycle audit. Phase 635 fixes the
separate message-packet serializer, not this same-agent path.

## Files

`src/js/BuiltinsObject.cpp`, `tests/suites/252-structured-clone-keeps-its-types.cpp`

## Described in

Phase 635's comparison of the packet and same-agent paths.

## Note

Do not repair only the example: preserve holes vs own `undefined`, trailing
length, sparse indices, named properties, getter order and failures, cycles,
prototype/setter isolation and transfer semantics. Node and the HTML standard
must be checked independently; transfer and DOM realm behavior are separate.
