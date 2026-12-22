# An array's places are not counted by the collector's threshold

Found by Phase 1051 (the cost audit of the methods that move elements) on
`main` at `58d2b05` and with its change: both are the same. The automatic
collector arms itself when an agent has allocated
`kDefaultAutoGcMinThreshold` = 8,192 cells since its last collection
(`new_cell` in `src/js/Heap.cpp`). An array's places are not cells: a loop that
makes one array of 100,000 places an iteration allocates 2 cells and 9.9 MB,
so the threshold is not reached and nothing is collected.

```js
for (var i = 0; i < 300; i++) {
    var a = [1, 2, 3]; a[12440] = 'v'; a[100000] = 'f'; a.length = 100001;
    var r = a.toReversed();
}
```

Measured with `build/litebird-main`, the process's peak RSS: **2,964 MB** as
written, **48 MB** with `gc()` in the body. The loop makes 600 cells in all and
`gc().collections_count` does not move. A place of an array's element vector
weighs about 92 bytes, so a receiver of 100,000 places is 8.7 MB and its
`toReversed()` answer as much again. Phase 1051's fuzzer of the far places was
killed at 3.9 GB for this reason, on both builds.

**Phase 1091:** array-place growth contributes to an
independent per-agent byte budget, and collections are still requested only at
safe points. The bounded reproduction is collected without an explicit `gc()`;
see [phase 1091](../phases/1091-array-storage-gc.md) and
[finding 1091](../findings/1091-array-storage-gc.md).

**Phase 1165:** a property map's entries and keys contribute to the same
budget, eight kilobytes at a time (`heap_account_spill`, called from
`PropertyMap::entry`); a loop whose garbage is property maps peaks at 44 MB
where it peaked at 93.5 MB, and a loop that allocates nothing still provokes no
collection where one adding a property each time provokes two more; see
[phase 1165](../phases/1165-a-property-maps-storage-counts-toward-the-budget.md)
and [finding 1165](../findings/1165-the-collector-could-not-see-a-property.md).

**Phase 1177:** a string's buffer contributes to the same budget, accounted in
`JsString::allocate`. The case Phase 1165 left unmeasured — a page that retains
a batch of long strings and drops it — is the worst of the three: 200 rounds of
a thousand 100,000-character strings is **killed at 3.9 GB on `main`** and peaks
at 119 MB with it; see
[phase 1177](../phases/1177-a-strings-text-counts-toward-the-budget.md) and
[finding 1177](../findings/1177-the-text-was-not-a-cell.md).

**Phase 1214:** hole bitmaps are accounted to the owning array's byte budget,
and element growth includes an estimate of the `std::deque` block map (one
pointer per estimated 512-byte block). The live-set threshold includes that
same deque estimate. The 1214 suite makes empty-deque sparse bitmaps and
deque-only arrays cross the byte threshold independently; see
[phase 1214](../phases/1214-array-hole-and-deque-storage-gc.md) and
[finding 1214](../findings/1214-the-bitmap-was-not-in-the-arrays-budget.md).

**Still open:** the deque model is an estimate, not allocator-reported
capacity; transient allocations while shifting hole bits and other
variable-sized native storage are not measured exactly. Array storage remains
an allocation-pressure estimate, not a strict resident-memory cap, and
collection still waits for a safe point. `gc()` is unchanged.

## Files

`src/js/Heap.cpp` (growth and live-set estimates), `include/litebird/js/Heap.hpp`
(the owning array storage hooks), `include/litebird/js/JsValue.hpp`
(`ArrayElements`), `src/js/JsValue.cpp`, `src/js/BuiltinsArray.cpp`,
`src/js/BuiltinsObject.cpp`, `src/js/JsEval.cpp` (hole-bit creation and copy
paths), `tests/suites/1091-array-storage-gc.cpp`,
`tests/suites/1214-array-storage-overhead-gc.cpp`.

## Described in

Phase 1051 ([`docs/phases/1051-the-moving-array-methods-walk-the-places-that-are-there.md`](../phases/1051-the-moving-array-methods-walk-the-places-that-are-there.md)),
finding 1051 ([`docs/findings/1051-the-moving-methods-walked-the-length.md`](../findings/1051-the-moving-methods-walked-the-length.md)).

## Note

The methods that copy (`toReversed`, `toSorted`, `with`, `toSpliced`, `slice`,
`map`) make an answer with a place for every index, as the standard says, so a
receiver of 100,000 places costs 8.7 MB an answer whatever the audit does. The
audit's own suite asks `gc()` for its garbage after each case for this reason.
