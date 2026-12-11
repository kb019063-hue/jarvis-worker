# ~~`splice` on a dense array loses a place, a hole or its length~~ **Done in Phase 1072**

**Done in Phase 1072** ([phase](../phases/1072-splice-on-a-dense-array-keeps-its-places.md),
[finding](../findings/1072-the-dense-path-of-splice-moved-its-holes-from-the-wrong-place.md)).
The dense branch now clears the removed places' holes before it shifts the rest,
and shifts from `start + dropped` instead of `start`, and it writes the receiver's
`length` as `length - dropped + inserted` through `set_length_or_throw`. The five
programs above answer Node v22.22.3; `tests/suites/1072-splice-on-a-dense-array-keeps-its-places.cpp`
holds them and two controls, and fails at its first assertion when either defect
is put back.

Found by Phase 1051 (the cost audit of the methods that move elements) on
`main` at `58d2b05` and with its change: both answer the same. The dense path
of `splice` — the branch taken when the receiver's element vector is its whole
length, `src/js/BuiltinsArray.cpp` after
`if (!dense_readable(array) || elements_of(array).size() != length)` — moves
its holes from the wrong place and never writes `length` back.

```js
var a = [1, , 3]; a.splice(1, 1, 'A', 'B');
// here [1, 'A', <hole>, 3] (keys 0,1,3): 'B' is lost; Node [1, 'A', 'B', 3]
var b = [1, , 3, , 5]; b.splice(2, 1);
// here 2 in b is true (a place holding undefined); Node false (a hole)
var c = [1, , 3, , 5]; c.splice(1, 3);
// here keys 1 (index 0 has become a hole); Node keys 0,1 (1 and 5)
var d = [1, 2, 3]; d.length = 40; d[39] = 'last'; d.splice(39, 1, 'A', 'B');
// here d.length is 40 with 'B' at index 40; Node 41. A push then overwrites 'B'.
var e = [1, 2, 3]; e.length = 40; e[39] = 'last'; e.splice(38, 2);
// here e.length is 40; Node 38
```

Two causes, both in that branch:

- `array_holes->shift(start, delta)` moves the holes at and after `start`; the
  holes at and after `start + dropped` are the ones that move (the places in
  `[start, start + dropped)` are dropped, whatever they were). Growing, the
  hole of a removed place is moved out of the range that is then cleared and
  lands on an inserted item; shrinking, a hole from the removed range lands
  below `start`, and a hole above the range lands in it and is cleared.
- The branch ends with `fill_species_result(result, splice_impl(elements_of(array), args), removed_holes)`
  and writes nothing to the receiver's `length`. An array whose length is its
  element count is right by accident; one whose `length` is its own entry
  (since Phase 288) keeps the old one, and a later `push` writes over a place
  `splice` made.

**Still open:** nothing. The holes at and after `start + dropped` shift by
`inserted - dropped`, the holes of the removed places are dropped, and the
receiver's `length` is written as `length - dropped + inserted`, whatever the
standard's step 8 asks of a read-only one. The generic path of `splice` (the
one Phase 1051 bounded) answers Node for these five programs.

## Files

`src/js/BuiltinsArray.cpp` (`splice`, the dense branch),
`tests/suites/1072-splice-on-a-dense-array-keeps-its-places.cpp`.

## Described in

Phase 1051 ([`docs/phases/1051-the-moving-array-methods-walk-the-places-that-are-there.md`](../phases/1051-the-moving-array-methods-walk-the-places-that-are-there.md)),
finding 1051 ([`docs/findings/1051-the-moving-methods-walked-the-length.md`](../findings/1051-the-moving-methods-walked-the-length.md)).

## Note

The audit's suite and fuzzers compare the change with `main`, which is why
neither caught this: `main` and the change are wrong the same way. It was
found by asking Node about holes, after the fuzzer's 69 lines where Node
differs from both. The generic path was probed with the same programs and
agrees with Node.
