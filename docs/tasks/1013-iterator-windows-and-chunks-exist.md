# `Iterator.prototype.windows` and `Iterator.prototype.chunks` exist

`Iterator.prototype.chunks` and `Iterator.prototype.windows` are both
`undefined`, and 73 test262 tests fail for their absence (36
`built-ins/Iterator/prototype/chunks`, 37 `windows`): `X is not a function`,
missing property descriptors, missing `length`.

`chunks(n)` groups the underlying iterator's values into disjoint fresh
arrays of length `n`, flushing a shorter tail array at exhaustion;
`windows(n)` slides a width-`n` window one value at a time, yielding a fresh
copy per step. `windows` takes a second argument, the undersized mode:
omitted or `undefined` means `"only-full"` (an undersized run yields
nothing), `"allow-partial"` yields the never-filled remainder once. The size
is an integral Number in 1..2^32-1 with no coercion (off-type is a
`TypeError`, off-range a `RangeError`); anything else for the undersized mode
is a `TypeError`. Every validation failure closes the underlying iterator
first, and `next` is read only after all arguments check out. Both are
ordinary lazy iterator helpers on `%IteratorHelperPrototype%`: `next` is
read once, a step abrupt completes without closing, natural exhaustion never
calls `return`, and `return` forwards until the helper completes.

The engine's helper machinery from Phase 531 (`IteratorHelperData` kinds,
`run_helper_next`, the installed `next`/`return`) is the shape to follow:
two new kinds beside Map/Filter/Take/Drop/FlatMap, with a traced value
buffer that chunks drains per yield and windows slides under its copies.

## Files

`src/js/BuiltinsIterator.cpp` (two helper kinds, two prototype methods),
`tests/suites/1013-*.cpp`

## Described in

The iterator-chunking proposal (`sec-iterator.prototype.chunks`,
`sec-iterator.prototype.windows`, Stage 4); test262
`built-ins/Iterator/prototype/{chunks,windows}/*`;
`tools/conformance/run_test262.py`

## Note

There is no engine oracle for these: Chromium 158 answers `undefined` for
both names, and so does Node. The proposal spec text
(`tc39/proposal-iterator-chunking`, `spec.emu`) leads instead — it settles
the one question the tests never ask, whether a trailing partial follows
full windows (it does not: only a buffer smaller than the window yields).
The spec text rides in the tests' `info` blocks the same way Phase 982's
did: the engine's helper objects play the generator's part, as the Phase
531 kinds do.
