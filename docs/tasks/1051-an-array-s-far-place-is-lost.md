# An array's far place is lost by the readers that ask `js_array_get`

Found by Phase 1051 (the cost audit of the methods that move elements) on
`main` at `58d2b05` and with its change: both answer the same, and the audit
did not change it. An index an array keeps in its property map is not read back
by `js_array_get` (`src/js/JsValue.cpp:885`). A place written more than 65,536
past the end of an array's element vector is stored in that map
(`create_array_data_property` in `src/js/BuiltinsArray.cpp:515`, and
`set_property`), and `js_array_get` answers `undefined` for a place past the
elements or on a hole as soon as `js_array_holes_read_undefined` says yes.
That function's note, "an index is in the property map only after
define_accessor", is not so.

```js
var a = [1, 2, 3]; a[70000] = 'far'; a.length = 200000;
a[70000]     // 'far' here, as in Node: the ordinary read finds it
a.shift();   // 1; then a[69999] is undefined here and 'far' in Node
```

Measured on `main` and with Phase 1051's change, against Node v22.22.3:

| the program | Node | here |
| :--- | :--- | :--- |
| `a.shift()`, then `a[69999]` | `far` | `undefined` |
| `a.pop()` with `length` 70001 | `far` | `undefined` |
| `a.reverse()`, then `a[129999]` | `far` | `undefined` |
| `for (var v of a)`, counting `v === 'far'` | 1 | 0 |
| `[...a]` with `length` 70001, then `[70000]` | `far` | `undefined` |
| `JSON.stringify(a)` with `length` 200000 | 999,993 characters | 999,992 (`null` where `far` is) |

Not affected: `a[70000]`, `70000 in a`, `Object.keys`, the descriptor,
`indexOf`, `includes`, `for…in`, `slice`, `map`, `forEach`, `filter`, `find`,
`reduce`, `join`, `toString`.

**Still open:** all of it. `js_array_get` is to answer with what the array's
own property map holds for the index, and then with what the chain answers,
before it answers `undefined`. The cheap test `js_array_holes_read_undefined`
gives has to stay cheap: an array with an index key in its property map is
rare, so a flag set where an index is put there would do it. The moving
methods read through `get_place` (`src/js/BuiltinsArray.cpp`), which is
`js_array_get`; `pop`, the array iterators and `JSON.stringify` ask
`js_array_get` themselves.

## Files

`src/js/JsValue.cpp` (`js_array_get`, `js_array_holes_read_undefined`, the
read at line 971), `src/js/BuiltinsArray.cpp` (`get_place`),
`src/js/BuiltinsJson.cpp:639`, `src/js/JsOps.cpp:1831`,
`include/litebird/js/IterationCursor.hpp:75`, a suite of its own.

## Described in

Phase 1051 ([`docs/phases/1051-the-moving-array-methods-walk-the-places-that-are-there.md`](../phases/1051-the-moving-array-methods-walk-the-places-that-are-there.md)),
finding 1051 ([`docs/findings/1051-the-moving-methods-walked-the-length.md`](../findings/1051-the-moving-methods-walked-the-length.md)).

## Note

Phase 1051 made the moving methods walk the places that are there; the walk
reads a far place as `undefined`, as the standard's loop did before it, so the
answers are unchanged and the fuzzer of that phase (6,000 cases with places up
to 71,000) shows `main` and the change agreeing line for line. The defect is
older than both and sits outside the file that phase changed.
