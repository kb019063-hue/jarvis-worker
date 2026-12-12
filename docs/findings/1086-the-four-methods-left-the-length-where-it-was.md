# The four methods left the length where it was

**Finding 1086.** An array's `length` is its element count until a write
makes it an entry of the array's property map: `a.length = 5` on `[1]` leaves
the entry there, because the element vector is shorter than 5 (Phase 288). A
write at the index that length names grows the vector up to the entry, and
the entry stays beside it, so `dense_path` sees as many elements as the
length says and takes the dense branch of `push`, `pop`, `shift` and
`unshift` (`src/js/BuiltinsArray.cpp`). That branch changed the vector and
never wrote `length`, which the standard's path writes last in all four. On
`main` at `96dec67b`, against Node v22.22.3, with `var a = [1]; a.length = 5;
a[5] = 'y';`: `a.push('P')` answered 6 (Node 7), `a.pop()` and `a.shift()`
left the length at 6 (Node 5), `a.unshift('U')` answered 6 (Node 7), and
`a.push('P'); a.pop()` answered `'y'` with the keys `0` (Node `'P'` with the
keys `0, 5`): the place `push` had written was lost.

The four dense branches now make that last write, Set(O, "length", n) with n
the element count, through `set_length_or_throw`, the helper the standard's
path and the dense `splice` use, and only for an array that has the entry: a
new `leave_length_as_element_count` returns at once when the property map is
empty or has no `length`, so an array that never had such an entry is asked
one question and nothing is written. The length setter drops the entry when
the value written is the element count, so the array is an ordinary array
again after one call. An array that has named properties pays one more
lookup of `length` for each call, about 20 ns; an array with none measures
the same as before.

Suite `tests/suites/1086-push-pop-shift-and-unshift-leave-an-array-s-length-behind.cpp`
holds 76 lines of answers that are Node's and passes; with `main`'s
`BuiltinsArray.cpp` in place of this phase's it fails on its assertion
(`status 1`, signal 6), 36 of the 76 lines being wrong there. A differential
fuzzer (`/tmp`, 28 operations, 27,000 cases over three seeds) differs from
`main` on 3,098 lines and from Node on 8: seven are `sort` on an array of one
place that cannot be written, and one is `pop` on a sealed array whose last
place is a hole, the row "A sealed array cannot shrink across an absent tail
index"; `main` answers all eight as this phase does. With test262 at
`2e58f87d8350`, `python3 tools/conformance/run_test262.py --binary
before=build/litebird-main --binary now=build/litebird built-ins/Array` prints
2,944 passes for each build and none that passes in one and not the other.
