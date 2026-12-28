# A far place was `undefined` to every reader that asked

**Finding 1078.** An array keeps an index written more than 65,536 past its
element vector in its property map: `a[70000] = 'far'` on `[1, 2, 3]` puts
`70000` there. `a[70000]` read it back, and so did `in`, `Object.keys`, the
descriptor and every method that reads by name. `js_array_get`
(`src/js/JsValue.cpp`) did not. For a place past the elements or on a hole it
asked `js_array_holes_read_undefined` whether anything could answer for the
index, and that function's first lines said no only for an accessor, an exotic
object or a prototype that holds an index. Its note — "an index is in the
property map only after define_accessor" — was not so, so it said yes and
`js_array_get` answered `undefined`.

The readers that ask `js_array_get` are the array iterator (`for…of`, spread,
`Array.from`, `values`, `entries`), `JSON.stringify`, `pop`, `shift`,
`reverse`, `sort`, `copyWithin`, and the copying methods through `get_place`.
On `main` at `2fb16a65`, against Node v22.22.3, with `a.length = 200000`:
`a.shift()` left `a[69999]` an own property holding `undefined` (Node `far`),
`a.pop()` with `length` 70001 returned `undefined` (Node `far`),
`a.reverse()` left `a[129999]` `undefined` (Node `far`), `for…of` counted no
`far` (Node one), and `JSON.stringify(a)` was 999,992 characters with `null`
where the far place is (Node 999,993).

The fix is in `PropertyMap`, which now counts the keys that begin with a digit
(`m_index_keys`, kept in `entry`, `erase` and `clear`; `index_keys()` reads
it). `js_array_holes_read_undefined` asks that count first and answers no when
it is not zero, so `js_array_get` looks the index up by name — in the array's
own map, then along the prototype chain — as it already did whenever the
answer was no. The cheap question stays one load, and no object grows:
`sizeof(PropertyMap)` is 88 bytes and `sizeof(JsObject)` 440, before and
after. The methods that move places needed nothing: `pop`, `shift`, `unshift`
and `splice` reach the walk of the places that are there through
`dense_readable`, which asks the same function.

Suite `tests/suites/1078-an-arrays-far-place-is-read-by-every-reader.cpp`
holds 105 lines of answers that are Node's and passes; with `main`'s
`JsValue.cpp`, `JsValue.hpp` and `JsOps.hpp` in place of this phase's it fails
on its assertion (`status 1`, signal 6), 43 of the 105 lines being wrong
there. A differential fuzzer (`/tmp`, 45 operations) agrees with Node on all
but 54 of 10,200 cases, and `main` answers those 54 as this phase does: 52 are
the dense `splice` of row 48 and two are `unshift` on an array whose `length`
is its own entry, a row this phase filed. With test262 at `2e58f87d8350`,
`python3 tools/conformance/run_test262.py --binary before=build/litebird-main
--binary now=build/litebird built-ins language annexB` prints 39,085 passes
for each build and none that passes in one and not the other.

What it costs: an array with a far place is slower to read from end to end,
because each place that is not an element is looked up by name —
`for…of` over 200,000 places 31.1 → 52.6 ms, `JSON.stringify` 6.84 → 27.4 ms,
spread of 70,001 places 6.77 → 15.0 ms. An array whose map holds no key that
begins with a digit measures the same on both builds.
