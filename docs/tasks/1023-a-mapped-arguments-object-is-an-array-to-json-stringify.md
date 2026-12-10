# A mapped `arguments` object is an array to `JSON.stringify`, and `Array.prototype.slice.call(arguments)` and `f.apply(null, arguments)` read the values the call was entered with: `(function (a) { a = 9; return [].slice.call(arguments); })(1)` gives `[1]` where the browser gives `[9]`

Found by the landing session on 10 December 2026, when it tried #1015 (a
mapped `arguments` object is walked by its iterator, not by its elements;
Serin) in Chromium 158. #1015 mends the walk (`for…of`, spread,
`Array.from`, destructuring) and loses nothing: of the 4,533 lines of the
page below, 902 differ from the browser on `main` and 490 with it. This row
is two things among those 490 that are older than #1015 and that it does
not claim; the third, the `length` that a place written past the end
raises, is #1015's own row.

**`JSON.stringify(arguments)` writes an array** (116 lines of the page):

| | Chromium 158 | here |
| :--- | :--- | :--- |
| `(function (a, b, c) { return JSON.stringify(arguments); })(1, 2, 3)` | `{"0":1,"1":2,"2":3}` | `[1,2,3]` |
| the same after `a = 9` | `{"0":9,"1":2,"2":3}` | `[1,2,3]` |

An arguments object is not an Array (`Array.isArray(arguments)` is false in
the browser), so `JSON.stringify` writes it as an object, key by key, and
reads each mapped place through the parameter. Here it is built as an
array (`make_arguments_object` uses `make_array`), and the serialiser takes
it for one and reads the elements.

**`slice` and `apply` read the elements, not the places** (22 and
22 lines):

| | Chromium 158 | here |
| :--- | :--- | :--- |
| `(function (a, b, c) { a = 9; return Array.prototype.slice.call(arguments); })(1, 2, 3)` | `[9,2,3]` | `[1,2,3]` |
| `(function (a, b, c) { a = 9; return (function () { return arguments[0]; }).apply(null, arguments); })(1, 2, 3)` | `9` | `1` |

The same snapshot #1015 found behind the iterator's fast path: a place that
is mapped onto a parameter is answered by `MappedArguments::get`, and a
path that reads the dense elements directly answers what the call was
entered with. `Array.prototype.map.call`, `Object.values`, `join` and an
index read are as the browser has them on the page.

**The page that found it.** 4,524 generated function bodies, each run by
`(0, eval)`: six shapes of function (sloppy with three parameters, strict,
one with a default, one with a rest parameter, an arrow inside a sloppy
function, two parameters), five calls (`(1,2,3)`, `(1)`, `()`,
`(1,2,3,4,5)`, `("a",undefined,null)`), twenty-three things done to the
object or the parameters first (a parameter written, an index written, one
deleted, `length` set, `defineProperty` with a value, a getter, read-only,
`freeze`, an own iterator, the iterator deleted, a write from `eval` and
from a closure), and twenty-seven readers (the walk in eight forms, seven
of them writing while they walk, and `slice`, `map`, `Object.values`,
`Object.keys`, `JSON.stringify`, `apply`, `concat`, `join`, an index, a
generator's `yield*`, `entries`). Nine more lines ask that a plain array
written while it is walked keeps what it had. The generator is in the note
in #1015 of 10 December.

Done is: the two tables read as the browser's column, with a suite that
holds them, and the page above (or a wider one) loses no line that `main`
has right. `tools/watch/try.sh` runs such a page three ways.

Done in Phase 1028
([phase](../phases/1028-a-mapped-arguments-object-to-json-slice-and-apply.md),
[finding](../findings/1028-json-slice-and-apply-bypassed-mapped-arguments.md)):
excluded `exotic` and `ObjectClass::Arguments` from `JsonWriter`'s `replacer`
and array serialization paths (`src/js/BuiltinsJson.cpp`), from
`Array.prototype`'s `dense_path`, `walk_present_indices`, `get_place`, and
`includes` (`src/js/BuiltinsArray.cpp`), and from `array_like_to_vector`'s
`array_snapshot()` fast path (`src/js/BuiltinsObject.cpp`), mending 151 of 490
remaining differences on the 4,533-line `ar.js` page against Chromium 158 with
0 lost (all remaining differences belong to Task 75's `length` behavior).

