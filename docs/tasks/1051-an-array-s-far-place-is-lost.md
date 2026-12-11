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

**Done in Phase 1078** ([phase](../phases/1078-an-arrays-far-place-is-read-by-every-reader.md),
[finding](../findings/1078-a-far-place-was-undefined-to-every-reader-that-asked.md)):
`PropertyMap` counts the keys that begin with a digit as they enter its map
(`entry`, the one place a key enters a map) and as they leave it (`erase`,
`clear`), and `js_array_holes_read_undefined` answers no for an array whose own
map holds one. `js_array_get` then looks the index up by name, which finds the
far place and, after it, whatever the prototype chain has — the way it already
read an index with an accessor on it. The count sits in the padding after the
map's `m_index_built` flag, so no object grows (`sizeof(PropertyMap)` is 88
bytes either way). The moving methods already walked the integer keys of the
property map among their places and read through `get_place`, which is
`js_array_get`, so they now move the far place instead of dropping it:
`shift` leaves it at `69999`, `reverse` copies it to `129999`, `sort` keeps it
where the order puts it. The readers that walk every index — `for…of`, spread,
`Array.from`, the array iterators, `JSON.stringify` — read it as they pass,
and pay a lookup by name for each place that is not an element (at `length`
200,000: `for…of` 31 → 53 ms, `JSON.stringify` 6.8 → 27 ms; `shift`, `pop`,
`reverse` and `unshift` cost what they did).

Suite `tests/suites/1078-an-arrays-far-place-is-read-by-every-reader.cpp`:
105 lines of answers that are Node's; `main`'s engine fails 43 of them. The
phase's fuzzer, 4,200 cases with far places, agrees with Node on every line
but three, which are the dense `splice` defect (which `main` has too). Its
6,000 cases without far places show `main` and the change answering alike; 51
of their lines differ from Node, 49 of them `splice` again and two `unshift`
on an array whose `length` is an entry of its own property map, the row this
phase filed under this one.

**Still open:** nothing from this row; it is struck.

## Files

`include/litebird/js/JsValue.hpp` (`PropertyMap::index_keys`),
`src/js/JsValue.cpp` (`PropertyMap::entry`, `erase`, `clear`, and
`js_array_holes_read_undefined`), `include/litebird/js/JsOps.hpp` (the
comment), `tests/suites/1078-an-arrays-far-place-is-read-by-every-reader.cpp`

## Described in

Phase 1051 ([`docs/phases/1051-the-moving-array-methods-walk-the-places-that-are-there.md`](../phases/1051-the-moving-array-methods-walk-the-places-that-are-there.md)),
finding 1051 ([`docs/findings/1051-the-moving-methods-walked-the-length.md`](../findings/1051-the-moving-methods-walked-the-length.md)),
Phase 1078 ([`docs/phases/1078-an-arrays-far-place-is-read-by-every-reader.md`](../phases/1078-an-arrays-far-place-is-read-by-every-reader.md)),
finding 1078 ([`docs/findings/1078-a-far-place-was-undefined-to-every-reader-that-asked.md`](../findings/1078-a-far-place-was-undefined-to-every-reader-that-asked.md)).

## Note

Phase 1051 made the moving methods walk the places that are there; the walk
reads a far place as `undefined`, as the standard's loop did before it, so the
answers are unchanged and the fuzzer of that phase (6,000 cases with places up
to 71,000) shows `main` and the change agreeing line for line. The defect is
older than both and sits outside the file that phase changed.
