# Finding 1214 — The bitmap was not in the array's budget

- **Phase:** [1214 — Array hole bitmaps and deque bookkeeping count toward automatic GC](../phases/1214-array-hole-and-deque-storage-gc.md)
- **Task:** [An array's places are not counted by the collector's threshold](../tasks/1051-an-array-s-places-are-not-counted-by-the-collector.md) (row 1051)
- **Suite:** `tests/suites/1214-array-storage-overhead-gc.cpp`
- **Date:** 2026-12-11

## Root cause

The automatic collector's array-storage counter followed growth in
`array_elements`. A sparse array may have no dense element slots at all and
still allocate a `Holes::bits` vector to represent absent indices. The
`std::deque<JsValue>` also has block-map bookkeeping not represented by its
logical number of places. Neither contribution reached the owning agent's byte
budget.

## Correction

The array's growth report now includes estimated deque block pointers, charged
at the existing logarithmic growth points. The live-set estimate includes the
same bookkeeping when it chooses the next threshold. Hole storage is accounted
through the owning `ArrayElements` heap: the first `Holes` object and bitmap
word growth both contribute, including when construction copies a bitmap.

The estimate intentionally does not expose allocator internals. It preserves
the safe-point request model, does not debit shrinks, and changes no JS-visible
semantics.

## Test evidence

The new suite tests the bitmap and deque estimate independently with the cell
threshold raised. Its sparse case fills 65,536 hole bits while keeping the
array's element deque empty; its second case crosses the byte threshold with
64-place arrays only when the modeled pointer bookkeeping is included.

```text
make -j2 suite SUITE=tests/suites/1214-array-storage-overhead-gc.cpp  passed
make -j2 suite SUITE=tests/suites/1091-array-storage-gc.cpp            passed
make -j2 test                                                        1090 engine suites passed; 114 cross-origin checks, 0 failures
```

These tests prove requests are armed, not that RSS is capped or allocator
bytes are measured exactly.
