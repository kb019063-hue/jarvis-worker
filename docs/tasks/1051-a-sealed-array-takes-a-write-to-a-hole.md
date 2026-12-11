# A sealed array takes a write to a hole

Found by Phase 1051 (the cost audit of the methods that move elements) on
`main` at `58d2b05` and with its change: both answer the same. On a sealed
array, a write to a place that is a hole inside the element vector succeeds,
where the standard's `Set` refuses it (sloppy mode silently, strict mode with a
`TypeError`). `set_property`'s array-index path (`src/js/JsValue.cpp`, the
branch at line 2243) asks whether the object is extensible only when
`index >= array_elements.size()`; a hole below that is filled without the
question.

```js
var a = [1, 2, 3]; a[5] = 'v5'; a[9] = 'v9'; a.length = 12; Object.seal(a);
a[3] = 'x';      // here: a[3] is 'x' and 3 in a is true; Node: undefined, false
a.sort();       // here: TypeError "Cannot delete property '9' of object",
                // after adding the places 3, 4, 5 and 6 (keys 0,1,2,3,4,5,6,9,10,11)
                // Node: TypeError "Cannot add property 3, object is not extensible", keys 0,1,2,5,9,10,11
```

**Still open:** all of it. A place that is not an own data property of a
non-extensible array is not to be written: the check belongs wherever the
place is a hole, not only past the end of the vector. What `sort` and the
other methods that write places then do on a sealed array follows from that
(`sort` throws before it writes anything, as Node does).

## Files

`src/js/JsValue.cpp` (`set_property`, the array-index branch), a suite of its
own.

## Described in

Phase 1051 ([`docs/phases/1051-the-moving-array-methods-walk-the-places-that-are-there.md`](../phases/1051-the-moving-array-methods-walk-the-places-that-are-there.md)),
finding 1051 ([`docs/findings/1051-the-moving-methods-walked-the-length.md`](../findings/1051-the-moving-methods-walked-the-length.md)).

## Note

The audit's fuzzer reached this through `sort` on a sealed array with holes
and reduced it to the one write above. A frozen array is not affected: its
places are refused. The defect is in the object's own write, not in a method,
so it is a task of its own.
