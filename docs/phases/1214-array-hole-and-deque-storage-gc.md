# Phase 1214 — Array hole bitmaps and deque bookkeeping count toward automatic GC

- **Finding:** [1214 — The bitmap was not in the array's budget](../findings/1214-the-bitmap-was-not-in-the-arrays-budget.md)
- **Task:** [An array's places are not counted by the collector's threshold](../tasks/1051-an-array-s-places-are-not-counted-by-the-collector.md) (row 1051)
- **Suite:** `tests/suites/1214-array-storage-overhead-gc.cpp`
- **Pull request:** `#1214`
- **Date:** 2026-12-11

## What was missing

Phase 1091 counted array element places, but an array also owns a sparse hole
bitmap and a `std::deque` backing store whose block map is not part of those
places. A sparse write can grow the bitmap while leaving the deque empty, and a
large deque has pointer bookkeeping beyond its `JsValue` slots. Those bytes did
not arm the per-agent automatic-collection request.

## What changed

`ArrayElements` now adds a bounded estimate of deque bookkeeping to the same
power-of-two growth reports as its element places: one pointer per estimated
512-byte block of elements. The container does not expose its true capacity or
allocator overhead, so this is deliberately an estimate rather than an
allocator-specific byte measurement. The live-set threshold after collection
uses the same deque estimate, preventing repeated array churn from ignoring
the newly charged bookkeeping when it sets its next threshold.

Every path that sets a hole bit now goes through `JsObject::set_array_hole_bit`.
It accounts the optional `Holes` side object once and the bitmap's power-of-two
word growth through the array's owning heap and agent. This includes sparse
writes, descriptor/accessor paths, array built-ins and the copied array state
used by construction. Shrinking or clearing holes does not subtract allocation
traffic. As before, accounting only requests collection; a safe point serves
it, stress mode remains separate, and no script-visible array answer changes.

## Verification

`tests/suites/1214-array-storage-overhead-gc.cpp` proves both sources
independently with the cell threshold raised: sparse arrays with 65,536 bitmap
bits and no element slots request collection from bitmap storage alone; arrays
of 64 elements request at the threshold computed with the estimated deque
bookkeeping. Both assertions exercise a local heap and its automatic request.

```text
make -j2 suite SUITE=tests/suites/1214-array-storage-overhead-gc.cpp  passed
make -j2 suite SUITE=tests/suites/1091-array-storage-gc.cpp            passed
make -j2 test                                                        1090 engine suites passed; 114 cross-origin checks, 0 failures
python3 tests/array/1091-memory-churn.py --iterations 30                0.169 s, 66,748 KiB peak; 10 automatic collections, result f 100001
```

## What remains open

This is allocation-pressure accounting, not a resident-memory limit. The
`std::deque` block model is a 512-byte estimate, not a report from the
allocator; capacity slack, transient storage in hole shifts, and other
variable-sized native storage are not measured exactly. Collection still
waits for a safe point, and storage reachable from live arrays remains live.
