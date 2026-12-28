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

**Done in Phase 1069:** the index setter now refuses creation in a dense hole
on any non-extensible array, after allowing own or inherited setters to run;
existing writable properties continue to work. A 352-answer Chromium/Node
trial mended 66 with none lost. See [phase 1069](../phases/1069-nonextensible-array-holes.md).
Sealed length shrinking across absent tail indices remains a
[separate task](1069-a-sealed-array-cannot-shrink-across-a-hole.md).

## Files

`src/js/JsValue.cpp` (`set_property`, the array-index branch), a suite of its
own.

## Described in

Phase 1051 ([`docs/phases/1051-the-moving-array-methods-walk-the-places-that-are-there.md`](../phases/1051-the-moving-array-methods-walk-the-places-that-are-there.md)),
finding 1051 ([`docs/findings/1051-the-moving-methods-walked-the-length.md`](../findings/1051-the-moving-methods-walked-the-length.md)).

## Note

The audit's fuzzer reached this through `sort` on a sealed array with holes
and reduced it to the one write above. Frozen data places are refused, but frozen arrays also used to skip own
and inherited setters; Phase 1069 corrects that related defect. The defect is in the object's own write, not in a method,
so it is a task of its own.
