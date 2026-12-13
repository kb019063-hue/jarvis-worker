# `push`, `pop`, `shift` and `unshift` leave an array's `length` behind

**Phase 1086, finding 1086.** The task is the row "`push`, `pop`, `shift` and
`unshift` leave an array's `length` behind", which Phase 1078 filed when its
fuzzer found two lines that differed from Node in the runs without a far
place. An array's `length` is its element count until a write makes it an
entry of the array's property map: `a.length = 5` on `[1]` leaves the entry
there, because the element vector is shorter than 5 and Phase 288 made sure
that no place is allocated for it. A write at the index that length names
grows the vector up to the entry, and the entry stays beside it.

```js
var a = [1]; a.length = 5; a[5] = 'y';   // length 6, places 0 and 5
```

`dense_path` (`src/js/BuiltinsArray.cpp`) sees six elements and a length of
six and takes the dense branch of the four methods. The dense branch changed
the vector and never wrote `length`, which the standard's path writes last in
all four: `push` after the items, `pop` after the delete, `shift` after the
move and the delete, `unshift` after the items — Set(O, "length", n).

## What was wrong

`main` at `96dec67b` against Node v22.22.3, on the array above:

| the program | Node | `main` |
| :--- | :--- | :--- |
| `a.push('P')` | 7 | 6 |
| `a.pop()` | `'y'`, length 5 | `'y'`, length 6 |
| `a.shift()` | 1, length 5 | 1, length 6 |
| `a.unshift('U')` | 7 | 6 |
| `a.push('P'); a.pop()` | `'P'`, length 6, keys `0, 5` | `'y'`, length 5, keys `0` |
| `var b = ['e0', 'e1', 'e2']; b.length = 4; b.fill('F'); b.push('A'); b.push('B')` | `F F F F A B`, length 6 | `F F F F B`, length 5 |

The fifth line is a place that is lost: `pop` reads the length it finds, 6,
takes the place at index 5 and cuts the vector to it, so the `'P'` that
`push` put at index 6 is gone. The sixth is a place that is written over:
after the first `push` the vector has five places and the entry still says 4,
so the second `push` finds `dense_path` false and takes the standard's path,
which writes index 4 — where `A` is. The fuzzer found that one in its run of
plain arrays (case 2458 of seed 12345).

The same array comes of `Object.defineProperty(a, 'length', { value: n })`,
of `fill` up to a length that was written, of `splice` growing it, and with
holes among the elements; all are in the suite. The receivers that take the
standard's path — a read-only length, a frozen or sealed array, an accessor,
an index on the prototype, a far index, an array-like object — were right
before and are right after. So were `fill`, `reverse`, `sort` and
`copyWithin`, which keep the length, and a write to `a.length` itself; the
dense branch of `splice` has written it through `set_length_or_throw` since
#1072.

## The change

One file, `src/js/BuiltinsArray.cpp`. A helper beside `set_length_or_throw`:

```cpp
void leave_length_as_element_count(const JsValue& array) {
    const JsObject* cell = array.object_val;
    if (cell == nullptr || cell->properties.empty() ||
        cell->properties.find("length") == cell->properties.end()) {
        return;
    }
    set_length_or_throw(array, elements_of(array).size());
}
```

and one call at the end of each dense branch: in `push` after the elements go
in; in `pop` in both of its endings (the last place is there, the last place
is a hole); in `shift` after the first place is taken out; in `unshift` after
the elements go in at the front. It makes the write the standard's path makes
last, Set(O, "length", n) with n the element count, through the helper the
standard's path and the dense `splice` use.

The task named two ways. This phase took the first — the four branches write
the length they leave — and not the second, `dense_path` refusing a receiver
whose `length` is an entry of its property map: an array that has the entry
keeps the fast path, and the change is five lines beside `splice`'s.

- **An array with no such entry is untouched.** Its property map is empty or
  has no `length`, the helper returns, and nothing is written. That is the
  array that was right by accident.
- **The write leaves no entry behind.** The length setter drops the entry
  when the value written is the element count (`src/js/JsValue.cpp`, the
  array length setter), so after one call the array is an ordinary array
  again and the next call finds nothing to write.
- **A read-only length never reaches the helper.** `dense_path` refuses such
  a receiver, and `push` and `unshift` ask `read_only_own` before they touch
  the vector. In `pop` and `shift` a getter on the prototype chain can run
  for a hole; the helper looks the entry up after it has run, so a length the
  getter made is written too.
- **The holes and the mapped places are the branches' own.** `pop` and
  `shift` move the hole bitmap and erase a mapped index as they did; the
  helper only writes the length.

## How it was verified

The `main` of this section is the build of `main` at `96dec67b`, the commit
this branch was branched from.

- **The suite.** `make suite SUITE=push_pop_shift_and_unshift_leave_an_array_s_length_behind`
  prints `1 suite(s) passed, each alone`. It holds 76 lines of answers that
  are Node's: the four methods and pairs of them on the array of the row,
  with holes among the elements, the other routes to such an array (`fill`,
  `defineProperty`, `splice`, an empty array, a thousand places), the
  receivers that take the standard's path whatever the length is, the methods
  that already kept the length, and arrays that never had such an entry. With
  `main`'s `BuiltinsArray.cpp` in place of this phase's, the same suite fails
  on the assertion (`status 1`, signal 6): 36 of the 76 lines are wrong
  there.
- **A differential fuzzer**, kept in `/tmp` and not in the tree. It builds an
  array of up to four places, sometimes with a hole, by one of ten routes (a
  length write followed by writes up to it or past it, `defineProperty` on
  `length`, `fill` up to a written length, `splice` at the length, or nothing
  at all), sometimes with a named property, a far index, a read-only length,
  frozen, sealed, an accessor, a place defined by `defineProperty`, a place
  deleted, or an index on the prototype; applies one to three of 28
  operations (the four methods with no, one or two items, `splice`,
  `reverse`, `sort`, `fill`, `copyWithin`, a write to `length`, a write to an
  index, `delete`, and pairs of the four); and prints the answers and a
  fingerprint — the length, the count of own keys and the first twelve, and
  the value or the hole at the first fourteen indices and at the last two.

  | run | cases | `main` ≠ Phase 1086 | Node ≠ Phase 1086 |
  | :--- | ---: | ---: | ---: |
  | every route, seed 12345 | 3,000 | 461 | 0 |
  | every route, seed 777 | 3,000 | 463 | 2 |
  | every route, seed 2024 | 3,000 | 482 | 0 |
  | a length write, then places up to it, seed 12345 | 3,000 | 573 | 0 |
  | a length write, then places up to it, seed 777 | 3,000 | 568 | 0 |
  | a length write, then places up to it, seed 2024 | 3,000 | 550 | 0 |
  | no length written (plain arrays), seed 12345 | 3,000 | 1 | 1 |
  | no length written (plain arrays), seed 777 | 3,000 | 0 | 2 |
  | no length written (plain arrays), seed 2024 | 3,000 | 0 | 3 |

  The eight lines where Node differs from this phase are not this phase's,
  and `main` answers each of them as this phase does. Seven are `sort` on an
  array of one place that cannot be written (frozen, or an accessor with no
  setter): the engine writes each sorted place back with Set, which such a
  place refuses, and Node v22 returns the array. One is `pop` on a sealed
  array whose last place is a hole, which is the row "A sealed array cannot
  shrink across an absent tail index".
- **The ten targets and the two document checks**, on the plain build with
  this write-up: `make test` (988 suites, and 114 cross-origin checks),
  `make conformance` (1973/1973), `make js-conformance` (1154/1158),
  `make dom-conformance` (678/678), `make url-conformance` (1188/1188,
  setters 284/284), `make xml-conformance` (1718/1718), `make wpt`
  (9570/9824 in 190 files, 254 fail as listed), `make diff-trees`, `make
  diff-xml` (0 differ), `python3 tools/ci/check_suites.py` and
  `python3 tools/ci/check_docs.py --base origin/main` (0 failures). `make
  fuzz` wants the sanitizer build; its parts on the plain build
  (`fuzz_parser.py`, `fuzz_pipeline.py`, `fuzz_xml.py`, `fuzz-media`,
  `fuzz-color`, `fuzz-brotli`, `fuzz-network`) ran without a finding.
  `python3 tools/conformance/run_test262.py --binary before=build/litebird-main
  --binary now=build/litebird built-ins/Array` (test262 at `2e58f87d8350`,
  3,083 tests) prints 2,944 passes for each build and `0 pass in now and not
  in before; 0 pass in before and not in now`.
- **What it costs**, on arrays that never had a `length` entry, medians of
  five runs of each binary (eight for the three `pop` rows):

  | the loop | `main` | Phase 1086 |
  | :--- | ---: | ---: |
  | 2,000,000 `push` into an emptied array | 1,502 ms | 1,453 ms |
  | 2,000,000 `push` and `pop` pairs | 2,293 ms | 2,278 ms |
  | 1,000,000 `pop` | 585 ms | 586 ms |
  | 20,000 `shift` on 1,000 places | 17 ms | 17 ms |
  | 2,000 `unshift` on 1,000 places | 2 ms | 2 ms |
  | 2,000,000 `push` into an array with a named property | 1,426 ms | 1,457 ms |
  | 1,000,000 `pop` on an array with a named property | 580 ms | 603 ms |
  | 1,000,000 `pop` on an array with twenty named properties | 654 ms | 676 ms |

  An array with no named property measures the same on both builds. An array
  that has named properties pays one more lookup of `length` in its property
  map for each call — the lookup `dense_path` already does once — which is
  about 20 ns a call, 4% of a `pop`. The other rows differ by 2% at most,
  which is inside the spread of five runs of one binary on this machine (up
  to 16%, on `push`).

## What is still open

- Nothing from this row; it is struck.
- **The eight lines where Node differs from this phase** (above): seven are
  `sort` on an array of one place that cannot be written, where the engine
  refuses the write the standard's algorithm makes and Node v22 does not, and
  one is the row "A sealed array cannot shrink across an absent tail index".
  No row is filed for the seven: the engine's answer is the one its reading
  of the standard's `sort` gives, and this phase did not look into it.
- **The lookup for an array with named properties** could be spared by
  handing the answer `dense_path` already has to the branch. It was not
  needed for the answers and is not written.
