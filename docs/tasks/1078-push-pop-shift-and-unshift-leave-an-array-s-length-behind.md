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
`reverse`, `sort` and `copyWithin` keep it. `splice` is wrong here too
(`a.splice(1, 1)` leaves 6 where Node has 5, `a.splice(6, 0, 'P')` leaves 6
where Node has 7); that is the row "`splice` on a dense array loses a place, a
hole or its length", which #1072 holds.

**Still open:** all of it. The four dense branches are to write the length
they leave — the element count, after `push`, `pop`, `shift` and `unshift`
alike — through `set_length_or_throw`, the helper the standard's path uses
and the one the dense branch of `splice` uses since #1072; or `dense_path` is
to refuse a receiver whose `length` is an entry of its property map, which
sends it down the standard's path. An array with no such entry is right today
by accident, and stays on the fast path either way.

## Files

`src/js/BuiltinsArray.cpp` (`push`, `pop`, `shift`, `unshift`, `dense_path`,
`dense_readable`), a suite of its own.

## Described in

Phase 1078 ([`docs/phases/1078-an-arrays-far-place-is-read-by-every-reader.md`](../phases/1078-an-arrays-far-place-is-read-by-every-reader.md)),
finding 1078 ([`docs/findings/1078-a-far-place-was-undefined-to-every-reader-that-asked.md`](../findings/1078-a-far-place-was-undefined-to-every-reader-that-asked.md)).

## Note

Phase 1078's fuzzer found it in the runs without a far place, where `main` and
the change agree line for line: 2 of 6,000 lines differ from Node, one in
each run, and no far place is in them. Phase 1078 changed none of these four
branches.
