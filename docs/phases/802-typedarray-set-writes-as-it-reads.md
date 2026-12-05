# `%TypedArray%.prototype.set` writes as it reads, and takes a primitive

**Phase 802, finding 802.** Two defects in `set` (§23.2.3.24), both in the
array-like path, both visible to script.

1. **The source was read before any write.** §23.2.1.6 reads index *k*,
   converts it, and writes index *k* before moving on. The engine collected the
   whole source into a list and wrote afterwards. Consequences: a getter that
   throws at index 2 left the target untouched (Node leaves `42,43` written),
   and a getter that reads the target saw none of the writes made so far.
2. **A primitive source was refused.** §23.2.3.24 step 3 applies `ToObject` to
   the source. `new Int8Array([1,2,3,4,5]).set("678", 1)` is `[1,6,7,8,5]` in
   Node; the engine threw `the source is not an object`.

## The change

`set` in `src/js/TypedArray.cpp` now does three things:

- `ToObject` on the source first, so a string is indexed and a number or
  boolean is an object with no elements and no `length`, which sets nothing.
- For a typed-array source, the existing §23.2.1.5 path is kept: read the whole
  source into a list, then write. The two views can share a buffer, and
  `a.set(a.subarray(0,3), 2)` on `[1,2,3,4,5]` must give `[1,2,1,2,3]`.
- For anything else, §23.2.1.6: read the length once, check the range against
  the target before any read, then for each index read, convert, and write, with
  the target's live length checked at each write.

## What it measures

| Scope | Before | After |
|---|---|---|
| `built-ins/TypedArray/prototype/set` | 39 of 110 | 45 of 110 |
| `built-ins/TypedArray` | 728 of 1,453 | 734 of 1,453 |
| whole suite (`built-ins language annexB`) | 37,907 | 37,913 |

A per-test diff against a base binary built from the same tree, one commit
earlier, shows **6 gained and 0 lost**, in the whole suite as well as in the
directory.

The remaining 65 `set` failures are out of this phase's scope: most need
`BigInt`/`BigInt64Array`, the rest need `$262` (detach), `Proxy`, or
`SharedArrayBuffer`.

## Checked against Node

`set("678",1)`, `set(0)`, `set(true,2)`, the throwing-getter partial write
`[42,43,3,4]`, the observable order `0,42,43,44,0` with the calls seen, the
overlap `[1,2,1,2,3]`, and the three RangeErrors all match Node v22.

The suite is `tests/suites/802-typedarray-set-writes-as-it-reads.cpp`.
