# `push`, `pop`, `shift` and `unshift` leave an array's `length` behind

Found by Phase 1078 (the readers of an array's far place) with its fuzzer, on
`main` at `2fb16a65` and with its change: both answer the same. `a.length = 5`
on `[1]` leaves the length in the array's property map, because the element
vector is shorter than 5 (Phase 288). A write at index 5 grows the vector to
six places, and the entry stays beside it. `dense_path` and `dense_readable`
(`src/js/BuiltinsArray.cpp`) see six elements and a length of six and take the
dense branch, and the dense branch of `push`, `pop`, `shift` and `unshift`
changes the vector and never writes `length`.

```js
var a = [1]; a.length = 5; a[5] = 'y';   // length 6, places 0 and 5
a.push('P');     // here a.length is 6 with 'P' at index 6; Node 7
a.pop();         // here 'y' and a.length 6; Node 'y' and a.length 5
a.shift();       // here 1 and a.length 6; Node 1 and a.length 5
a.unshift('U');  // here 6; Node 7
a.push('P'); a.pop();   // here 'y' and the keys 0; Node 'P' and the keys 0, 5
```

The last line is the place that is lost: `pop` reads the length it finds, 6,
takes the place at index 5 and cuts the vector, so the `'P'` that `push` put
at index 6 is gone. A write to `a.length` itself moves it, and `fill`,
`reverse`, `sort` and `copyWithin` keep it. `splice` was wrong here too
(`a.splice(1, 1)` left 6 where Node has 5, `a.splice(6, 0, 'P')` left 6
where Node has 7); that was the row "`splice` on a dense array loses a place,
a hole or its length", which #1072 has since fixed.

**Done in Phase 1086** ([phase](../phases/1086-push-pop-shift-and-unshift-leave-an-array-s-length-behind.md),
[finding](../findings/1086-the-four-methods-left-the-length-where-it-was.md)):
the first of the two ways. The four dense branches now make the write the
standard's path makes last, Set(O, "length", n) with n the element count,
through `set_length_or_throw`: a new `leave_length_as_element_count` beside
it is called at the end of each — in `push` and `unshift` after the elements
go in, in `pop` in both of its endings, in `shift` after the first place is
taken out. It returns at once when the array's property map is empty or has
no `length`, so an array that never had such an entry is asked one question
and nothing is written; the length setter drops the entry when the value
written is the element count, so the array is an ordinary array again after
one call. An array that has named properties pays one more lookup of `length`
for each call, about 20 ns; an array with none measures the same as before.

Suite `tests/suites/1086-push-pop-shift-and-unshift-leave-an-array-s-length-behind.cpp`:
76 lines of answers that are Node's; `main`'s engine fails 36 of them. The
phase's fuzzer, 27,000 cases over three seeds, differs from `main` on 3,098
lines and from Node on 8, which are not this row's: seven are `sort` on an
array of one place that cannot be written, and one is `pop` on a sealed array
whose last place is a hole (the row "A sealed array cannot shrink across an
absent tail index").

**Still open:** nothing from this row; it is struck.

## Files

`src/js/BuiltinsArray.cpp` (`leave_length_as_element_count`, and `push`,
`pop`, `shift`, `unshift`),
`tests/suites/1086-push-pop-shift-and-unshift-leave-an-array-s-length-behind.cpp`

## Described in

Phase 1078 ([`docs/phases/1078-an-arrays-far-place-is-read-by-every-reader.md`](../phases/1078-an-arrays-far-place-is-read-by-every-reader.md)),
finding 1078 ([`docs/findings/1078-a-far-place-was-undefined-to-every-reader-that-asked.md`](../findings/1078-a-far-place-was-undefined-to-every-reader-that-asked.md)),
Phase 1086 ([`docs/phases/1086-push-pop-shift-and-unshift-leave-an-array-s-length-behind.md`](../phases/1086-push-pop-shift-and-unshift-leave-an-array-s-length-behind.md)),
finding 1086 ([`docs/findings/1086-the-four-methods-left-the-length-where-it-was.md`](../findings/1086-the-four-methods-left-the-length-where-it-was.md)).

## Note

Phase 1078's fuzzer found it in the runs without a far place, where `main` and
the change agree line for line: 2 of 6,000 lines differ from Node, one in
each run, and no far place is in them. Phase 1078 changed none of these four
branches. Phase 1086 measured the table above again on `main` at `96dec67b`:
the same answers, with `splice` right since #1072.
