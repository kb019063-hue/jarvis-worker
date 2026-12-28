# An array's far place is read by every reader

**Phase 1078, finding 1078.** The task is the row "An array's far place is
lost by the readers that ask `js_array_get`", which Phase 1051 filed when it
made the methods that move places walk only the places that are there. An
array's places are its element vector, and — for an index written more than
65,536 past the end of that vector — its property map. `a[70000] = 'far'` on
`[1, 2, 3]` puts `70000` in the map, with the length beside it. The ordinary
read `a[70000]` found it; every reader that goes through `js_array_get` did
not.

## What was wrong

`js_array_get` (`src/js/JsValue.cpp`) answers an element from the vector. For
a hole or a place past the end it asks `js_array_holes_read_undefined` whether
anything can answer for the index, and answers `undefined` when that says no.
Its test of the array's own properties was this:

```cpp
    // Its own: an index is in the property map only after define_accessor.
    if (cell->has_accessors || cell->exotic || cell->has_legacy_getters || cell->lookup_fallback) return false;
```

The comment is not so: a far place is a data property in the map, and no
accessor is on the object. The function looked at the prototype chain for an
index and never at the array's own map, so it said yes and `js_array_get`
answered `undefined`.

Who asks `js_array_get`: the array iterator (`for…of`, spread, `Array.from`,
`values`, `entries`), `JSON.stringify`, `pop`, `shift`, and every method that
moves or copies places — `unshift`, `splice`, `reverse`, `sort`, `copyWithin`,
`toReversed`, `toSorted`, `toSpliced`, `with`, `slice` — through `get_place`,
which is `js_array_get` for an ordinary array. `main` at `2fb16a65` against
Node v22.22.3, on `var a = [1, 2, 3]; a[70000] = 'far'; a.length = 200000`:

| the program | Node | `main` |
| :--- | :--- | :--- |
| `a.shift()`, then `a[69999]` | `far` | `undefined` |
| `a.pop()` with `length` 70001 | `far` | `undefined` |
| `a.reverse()`, then `a[129999]` | `far` | `undefined` |
| `for (var v of a)`, counting `v === 'far'` | 1 | 0 |
| `[...a]` with `length` 70001, then `[70000]` | `far` | `undefined` |
| `JSON.stringify(a)` | 999,993 characters | 999,992 (`null` where `far` is) |
| `a.toReversed()[129999]` | `far` | `undefined` |

The methods that move places moved the far place as `undefined`. `shift`'s
walk already visits the far place and writes what it reads one place down, so
after it `Object.keys` was `0, 1, 69999` — Node's keys — with `a[69999]` an
own property holding `undefined`. The methods that read by name — `a[i]`, `in`,
`Object.keys`, the descriptor, `indexOf`, `includes`, `for…in`, `slice`, `map`,
`forEach`, `filter`, `find`, `reduce`, `join`, `toString` — were right, which
is why the defect was not seen: no test read a far place through the
iterator.

## The change

Three files. An array whose own map holds no key that begins with a digit is
untouched, down to the paths its methods take.

- **`PropertyMap` counts the keys that begin with a digit**
  (`include/litebird/js/JsValue.hpp`, `src/js/JsValue.cpp`). `entry` — the one
  place a key enters a map, which already bumped the global count
  `g_index_named_keys` for such a key — adds one, `erase` subtracts one and
  `clear` sets the count back to zero; `index_keys()` reads it. The count
  sits in the padding after `m_index_built`: `sizeof(PropertyMap)` is 88 bytes
  and `sizeof(JsObject)` 440, before and after.
- **`js_array_holes_read_undefined` asks it first**: an array whose own map
  holds such a key answers no. The question stays one load, as the task asked.
- **`js_array_get` then looks the index up by name**, which is what it already
  did whenever the answer was no: `get_property` finds the far place in the
  array's own map, then whatever the prototype chain has, and runs a getter if
  one is there.

Nothing else had to change, and that is the point of fixing it here. The
moving methods already list the integer keys of the property map among the
places they walk (`few_places`, Phase 1051) and already read through
`get_place`, which is `js_array_get`; with the far place read, the walk moves
it as it moves any other place — `shift` to `69999`, `reverse` to `129999`,
`sort` to index 3 among the items — and `pop` returns it. The methods that
copy read only the places that are there, so `toReversed`, `toSorted`,
`toSpliced` and `with` carry it into their answer. `pop`, `shift`, `unshift`
and `splice` reach that walk because `dense_readable` asks
`js_array_holes_read_undefined`, which now says no for such an array; `push`
asks `dense_path`, which an array with a far place never passes (its length
is past its element vector).

A key that begins with a digit but is not an index counts as one, so an
array that holds `a['1e3'] = 'n'` or `a['0x10'] = 'm'` takes the same paths
as one with a far place. Its holes read `undefined` as before, and `pop`,
`shift` and `unshift` answer as they did; `splice` no longer takes its dense
branch, and answers as Node does where it did not —
`var a = [1, , 3]; a['1e3'] = 'n'; a.splice(0, 1)` left the keys `0, 1, 1e3`
and now leaves `1, 1e3`, which is what Node v22.22.3 leaves. Counting
canonical indices only (`parse_array_index`) would keep such an array on the
dense paths; the digit test is the one the chain check and the global count
already use, and the long way is the standard's.

## What it measures

One call on an array with a far place, in milliseconds: `main` at `2fb16a65`
/ with this phase. Each figure is the least of five loops in the least
contended of three runs (`build/litebird-main --run-js` and
`build/litebird --run-js`, `Date.now()`).

| | `length` | `main` | Phase 1078 |
| :--- | ---: | ---: | ---: |
| `shift()` | 200,000 | 0.14 | 0.14 |
| `unshift(0)` | 200,000 | 0.14 | 0.14 |
| `pop()` | 70,001 | 0.00 | 0.00 |
| `reverse()` | 200,000 | 0.53 | 0.52 |
| `splice(1)` | 200,000 | 4.92 | 5.39 |
| `for…of` | 200,000 | 31.1 | 52.6 |
| `[...a]` | 70,001 | 6.77 | 15.0 |
| `JSON.stringify(a)` | 200,000 | 6.84 | 27.4 |
| `toReversed()` | 200,000 | 6.03 | 7.24 |
| `toSorted()` | 200,000 | 5.63 | 6.86 |
| `with(70000, 'x')` | 200,000 | 5.45 | 6.83 |
| `slice()` | 200,000 | 4.89 | 5.27 |

The methods that move places cost what they did: they already walked the few
places that are there, and they still do. The readers pay for the answer they
did not give before: each place that is not an element is now looked up by
name, so `for…of` takes 1.7 times as long and `JSON.stringify` four times,
and the methods that read the places that are there — `toReversed`,
`toSorted`, `with`, `slice`, `splice(1)` — 1.1 to 1.25 times. That is the
cost of an array that holds an index in its own map, which is rare, and the
numbers are absolute: 21 ms more for 200,000 places.

An array whose map holds no key that begins with a digit is not affected.
Twenty thousand calls or 2,000,000 reads each, `main` → Phase 1078: `shift`
on 1,000 places 1.91 → 1.86 ms, `pop` 1.91 → 1.88, `reverse` 15.5 → 15.6,
`splice(1)` 4.01 → 3.87, `sort` 422 → 415, `toReversed` 89.7 → 88.8, `slice`
115 → 111; `for…of` over 1,000 places half of them holes 315 → 306,
`JSON.stringify` of it 82.8 → 84.9, a read of a hole 1,583 → 1,591; 200,000
inserts and erases in a property map 268 → 250, in an array's 275 → 257. The
builds differ by 7% at most, which is inside the spread of three runs of one
binary on this machine (up to 19%, on `toReversed` and on an array's named
keys).

## How it was verified

The `main` of this section is the build of `main` at `2fb16a65`, the commit
this branch merged when it was claimed. #1069 landed on `main` afterwards
(`9ed249f7`), the branch merges it, and the targets below ran on that merge.

- **The suite.** `make suite SUITE=an_arrays_far_place_is_read_by_every_reader`
  prints `1 suite(s) passed, each alone`. It holds 105 lines of answers that
  are Node's: the readers, the methods that move places, a hole among the
  elements beside a far place, two far places, a place in the dense gap, the
  place deleted or cut off by `length`, a far place with attributes of its
  own, an index on the prototype as well, and a plain object, which is
  untouched. With the three files of `main` at `2fb16a65` (`JsValue.cpp`,
  `JsValue.hpp`, `JsOps.hpp`) in place of this phase's, the same suite fails
  on the assertion (`status 1`, signal 6): 43 of the 105 lines are wrong
  there.
- **A differential fuzzer**, kept in `/tmp` and not in the tree. It builds an
  array with a few elements, holes among them, up to three far places, a place
  in the dense gap, a length that may be shorter than a place, and sometimes
  attributes on one place; applies one of 45 operations, 43 kinds (the moving
  methods, the copying methods, the iterators, `JSON.stringify`, the readers
  by name, `delete`, a shorter `length`, a new far place); and prints a
  fingerprint of the answer — length, count of own keys, and the value or the
  hole at every index that was written, its neighbours, and the ends.

  | run | cases | `main` ≠ Phase 1078 | Node ≠ Phase 1078 |
  | :--- | ---: | ---: | ---: |
  | far places, seed 12345 | 1,200 | 146 | 0 |
  | far places, seed 777 | 1,500 | 184 | 1 |
  | far places, seed 2024 | 1,500 | 171 | 2 |
  | no far place, seed 99 | 3,000 | 0 | 24 |
  | no far place, seed 4242 | 3,000 | 0 | 27 |

  The 54 lines where Node differs from this phase are not this phase's, and
  `main` answers each of them as this phase does. 52 are `splice`: the dense
  branch of `splice` (the row "`splice` on a dense array loses a place, a hole
  or its length", which #1072 holds) moves the holes from the wrong place and
  never writes `length` — `var b = [1, 2, 3]; b.length = 40; b[39] = 'last';
  b.splice(39, 1, 'A', 'B')` leaves `b.length` 40 where Node has 41. The
  other two are `unshift` on an array whose `length` is an entry of its own
  property map, which is the row "`push`, `pop`, `shift` and `unshift` leave
  an array's `length` behind", filed under this one. Without a far place the
  two builds answer alike on all 6,000 cases.
- **The ten targets and the two document checks**, on the plain build of the
  merge `1616b860` with this write-up: `make test` (982 suites, and 114
  cross-origin checks), `make conformance` (1973/1973), `make js-conformance`
  (1154/1158), `make dom-conformance` (678/678), `make url-conformance`
  (1188/1188, setters 284/284), `make xml-conformance` (1718/1718), `make wpt`
  (9570/9824 in 190 files, 254 fail as listed), `make diff-trees`, `make
  diff-xml` (0 differ), `python3 tools/ci/check_suites.py` and
  `python3 tools/ci/check_docs.py --base origin/main`. `make fuzz` wants the
  sanitizer build; its parts on the plain build (`fuzz_parser.py`,
  `fuzz_pipeline.py`, `fuzz_xml.py`, `fuzz-media`, `fuzz-color`,
  `fuzz-brotli`, `fuzz-network`) ran without a finding.
  `python3 tools/conformance/run_test262.py --binary before=build/litebird-main
  --binary now=build/litebird built-ins language annexB` (test262 at
  `2e58f87d8350`, 47,967 tests) prints 39,085 passes for each build and `0
  pass in now and not in before; 0 pass in before and not in now`.

## What is still open

- **The readers that walk every index of such an array are slower** (the
  table above). A cheaper path would look the index up in the array's own map
  first and answer `undefined` when the chain is known clean, as
  `js_array_holes_read_undefined` already remembers it. It was not needed for
  the answers and is not written.
- **A key that begins with a digit but is not an index counts as one**
  (`a['1e3'] = 1`). Such an array takes the long way for its holes and the
  standard's path in `pop`, `shift`, `unshift` and `splice` until the key is
  erased. The answers tried are Node's, and one of them was not the engine's
  before (above). Counting canonical indices only (`parse_array_index`) would
  be exact, and costs a parse on every key that enters any map.
- **The dense `splice` defect** is what 52 of the fuzzer's 54 differences
  from Node are; it is the row "`splice` on a dense array loses a place, a
  hole or its length", which #1072 holds.
- **`push`, `pop`, `shift` and `unshift` leave an array's `length` behind** —
  a new row under this one, which this phase filed and did not touch:
  `var a = [1]; a.length = 5; a[5] = 'y'; a.push('P')` leaves `a.length` 6
  where Node has 7. It is what the other two lines are.
- The row "An array's places are not counted by the collector's threshold"
  (also from Phase 1051) is untouched: this phase made no array cheaper to
  keep, and the fuzzer and the suite ask `gc()` for their garbage after each
  case.
