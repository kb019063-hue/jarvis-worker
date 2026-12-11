# The array methods that move places walk the places that are there

**Phase 1051, finding 1051.** The task is the last sentence of the row "An array
method no longer copies its receiver, since Phase 129": the methods that *move*
elements — `reverse`, `sort`, `splice`, `fill`, `copyWithin`, `shift`,
`unshift`, `with`, `toSpliced` — and the iterator objects were not audited for
*cost* (only for answers), and some still loop to `length_of`. They did. Since
Phase 288 a length is not storage: `[1, 2, 3]` with `length` a million holds
three places, and each of those methods asked a million questions about places
that are not there.

One call on `[1, 2, 3]` with `length` N, in milliseconds: `main` at `58d2b05` /
with this phase / Node v22.22.3.

| | N = 1,000,000 | N = 4,000,000 | N = 100,000,000 |
| :--- | ---: | ---: | ---: |
| `shift()` | 153 / 0 / 0 | 620 / 0 / 3 | 15,234 / 0 / 8,419 |
| `unshift(0)` | 159 / 0 / 8 | 624 / 0 / 32 | 15,244 / 0 / 8,637 |
| `splice(0, 1)` | 155 / 0 / 1 | 619 / 0 / 29 | 15,202 / 0 / 8,371 |
| `splice(1, 1, 'x', 'y')` | 156 / 0 / 12 | 619 / 0 / 28 | 15,419 / 0 / 8,339 |
| `reverse()` | 179 / 0 / 1 | 720 / 0 / 32 | 18,309 / 1 / 3,976 |
| `sort()` | 142 / 0 / 14 | 567 / 0 / 40 | 14,645 / 0 / 9,673 |
| `copyWithin(0, 1)` | 151 / 0 / 34 | 607 / 0 / 135 | 15,635 / 0 / 8,221 |
| `splice(1)` | 213 / 77 / 7 | 885 / 295 / 23 | not run: the answer has N places |
| `fill()` | 218 / 57 / 1 | 904 / 241 / 4 | not run: the answer has N places |
| `toReversed()` | 121 / 99 / 3 | 495 / 395 / 23 | not run: the answer has N places |
| `toSorted()` | 218 / 113 / 11 | 883 / 406 / 72 | not run: the answer has N places |
| `with(1, 'x')` | 123 / 98 / 46 | 564 / 401 / 212 | not run: the answer has N places |
| `copyWithin(1, 0, 2)`, `toSpliced(1, N - 2)`, `fill(0, 0, 3)` | 0 / 0 / 0 | 0 / 0 / 24 | 0 / 0 / 0 |

## The change

All of it is in `src/js/BuiltinsArray.cpp`, beside the helpers the methods
already share.

- **`places_may_be_bounded(object)`** says when a loop over the places cannot be
  seen: nothing it does may run a script or reach a host hook, and every place
  `HasProperty` says yes to has to be the receiver's own. An accessor on an
  index of the receiver, an index anywhere on the chain (an element of
  `Array.prototype` is one), an exotic object, a host hook, an `arguments` or a
  String object in the chain: each sends the receiver back to the standard's
  loop.
- **`few_places(object, limit, places)`** lists the own places below `limit`,
  ascending and without repeats: an array's elements that are not holes, and
  the integer keys of its property map. It says no — and the caller keeps the
  standard's loop — for a length below `kFewSteps` (16) and for a receiver
  whose own storage (property map and element vector together) is more than an
  eighth of the length. A receiver that holds a place at nearly every index is
  asked about every index at the same cost either way.
- **`walk_effective_steps(places, lo, hi, source, target, ascending, step)`**
  calls `step(k)` for the iterations of a loop `k` from `lo` to `hi` that can do
  anything: those where the place it reads, `k + source`, or the place it
  writes, `k + target`, is one of the places. The loop's own writes never make
  a later iteration's source a place, because each caller copies in the
  direction that reads nothing it has written; so the places taken before the
  loop are the places every iteration sees. The iterations in between read a
  place that is not there and delete one that is not there, which is what the
  standard's loop does to them.
- **`fill_may_write_elements(array)`** says when `fill` may write its range into
  the element vector one place after another instead of asking `Set` for each:
  a plain array that is not frozen, sealed or non-extensible, with no index in
  its property map, whose chain cannot answer for an index and whose `length`
  can be written.

What each method does with them:

| method | with the places |
| :--- | :--- |
| `shift`, `unshift` | the move loop visits the iterations at a place or beside one; `shift` then deletes the last place if it is there |
| `splice` | the removed array is filled from the places in the removed range, and the loop that moves the rest down or up visits the effective iterations; the tail deletes of the shrinking form are the places from `len - dropped + inserted` up. The species constructor runs first, as the standard has it; the walk is taken only if it gave back a plain array |
| `reverse` | the pairs a place is in: `lower` itself, or `upper = length - 1 - lower` |
| `sort` | the items are read from the places, in order; after the comparator has run the trailing deletes are asked of the places that are there then, because a comparator is script and may have put places anywhere |
| `copyWithin` | the copy loop visits the effective iterations, when it copies 16 places or more |
| `toSpliced`, `toReversed`, `toSorted`, `with` | only the places the source has are read, in the standard's order; every place of the answer is still written |
| `fill` | a range of 16 places or more is written into the element vector directly: the vector is grown to the end of the range, the places before it that the vector did not hold stay holes, and every place of the range becomes an element |

## What it measures

Twenty thousand calls on `[1, 2, 3]` with `length` 200 (milliseconds, `main` →
with this phase; every answer is the same):

| | `main` | here | | | `main` | here |
| :--- | ---: | ---: | :--- | :--- | ---: | ---: |
| `shift` | 616 | 71 | | `copyWithin(0, 1)` | 610 | 78 |
| `unshift(0)` | 623 | 71 | | `copyWithin(0, 1, 100)` | 323 | 71 |
| `splice(1, 1, 'x', 'y')` | 671 | 104 | | `copyWithin(0, 1, 3)` | 62 | 61 |
| `reverse` | 1,012 | 282 | | `fill()` | 745 | 279 |
| `sort` | 592 | 87 | | `fill(0, 0, 20)` | 126 | 84 |
| `toReversed` | 336 | 264 | | `fill(0, 0, 3)` | 54 | 55 |
| `toSorted` | 671 | 320 | | `with(1, 'x')` | 380 | 298 |
| `toSpliced(1, 198)` | 78 | 86 | | `shift`, `length` 100 | 330 | 73 |

The shapes that do not take the walk are where they were: a dense array of 200
elements (`shift` 48 → 28, `unshift` 35 → 23, `reverse` 51 → 41, `sort` 239 →
185 of 5,000 calls, `copyWithin` 26 → 21, `fill` 28 → 24, `toReversed` 331 →
274), a holey one (`shift` 44 → 42, `sort` 117 → 116) and an array-like of
three places (`shift` 291 → 257, `reverse` 279 → 245, of 100,000 calls).

The floor, 40,000 calls on `[1, 2, 3]` with `length` n: at n = 16, 20 and 24
the two builds are the same within noise (the 1/8 rule keeps the walk off below
24); from n = 32 the walk wins and stays flat.

| n | `shift` | `reverse` | `sort` | `shift` on `{0: 1, 1: 2, 2: 3, length: n}` | `shift` on `[1, , 3]` |
| ---: | ---: | ---: | ---: | ---: | ---: |
| 24 | 254 → 242 | 324 → 328 | 265 → 268 | 174 → 189 | 248 → 242 |
| 32 | 300 → 152 | 400 → 240 | 313 → 169 | 198 → 128 | 325 → 158 |
| 48 | 435 → 152 | 611 → 283 | 511 → 170 | 266 → 123 | 425 → 149 |
| 64 | 470 → 154 | 676 → 294 | 494 → 183 | 289 → 129 | 465 → 153 |

`tools/bench/bench_delete_shift.py --reference "" --reps 3` gives the same
results and the same times on both builds: delete 50k keys 107 / 107 ms,
reinsert after erase 85 / 86, shift until empty 80 / 80, unshift 20k times
21 / 20, splice the first half 47 / 47, enumerate 4 / 4.

The iterator objects were measured and not changed: a million steps over
`[1, 2, 3]` with `length` a million take 123 / 131 ms for `for…of` (`main` /
here), 1,126 / 1,158 for `a.values()`, 970 / 863 for `a.keys()` and 1,833 /
1,966 for `a.entries()`; Node takes 16, 12, 9 and 16 ms. That is about a
microsecond a step, which is the cost of a call through a native function in
this VM and not of a walk over the length.

## What it holds to

`tests/suites/1051-the-moving-array-methods-walk-the-places-that-are-there.cpp`
has 54 lines of answers, each Node v22.22.3's: the moving and copying methods
on a receiver of a million places with a hole in it; the lengths 1 to 100,
below and above the floor; and the receivers that must keep the standard's loop
whatever their length — an accessor on an index, an index on the prototype, a
frozen array, a sealed one, a read-only `length`, a non-configurable place, a
non-writable one, a species constructor, a String object, a typed array,
`arguments`, an array-like, a comparator that writes. The last ten lines are
ten million places, each of which must finish in half a second: on `main` eight
of the ten take 1.5 s. The suite passes with the change and fails without it.

Two differential fuzzers, outside the repository, compare `main`, the change
and Node line for line, with the receiver's length, its places, its holes and
its shape (plain, frozen, sealed, read-only `length`, non-configurable,
non-writable, an accessor, an index on the prototype, a species constructor)
drawn at random:

| | cases | `main` and the change | Node differs from both |
| :--- | ---: | :--- | ---: |
| the eighteen operations | 6,000 | the same on every line | 69 lines |
| `fill` | 6,000 | the same on every line | 58 lines |
| places up to 71,000 | 160 | the same on every line | 37 lines |

The lines where Node differs are not this phase's: they are the same lines on
`main`, and the three defects that were looked into are filed as tasks (below).

## What is still open

- **The methods that copy stay linear in the length.** `toReversed`, `toSorted`,
  `with` and `toSpliced` make an answer with a place for every index, as the
  standard says (`[1, , 3].toReversed()` has three own places, the middle one
  `undefined`), so a million places cost 98–113 ms to answer and about 92 MB to
  hold.
  What the walk saves is the million reads of places that are not there:
  121 → 99 ms, 218 → 113, 123 → 98 at a million.
- **`splice(1)` and `fill()` stay linear in what they make**: the removed array
  and the filled range. `splice(1)` is 213 → 77 ms at a million.
- **The iterator objects** were measured (above) and not changed.
- **`pop`** is not in the row's list and was not audited; it reads through the
  same `get_place` as the methods that were.
- **Four defects found beside the audit, none of them fixed here**, each a task
  with a row under this one: an array's far place is lost by the readers that
  ask `js_array_get`; a sealed array takes a write to a hole; `splice` on a
  dense array loses a place, a hole or its length; an array's places are not
  counted by the collector's threshold.
- The rest of the row is where it was: of the 153 remaining failures in
  `built-ins/Array`, 133 need `BigInt`/`Proxy`/`$262`, 2 hit the 16-million
  `kMaxWalkedIndices` bound and 18 sit outside `BuiltinsArray.cpp`.
