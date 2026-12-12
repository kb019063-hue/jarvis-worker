# Phase 1082 — sealed arrays can shrink over holes

A sealed array's existing indices are non-configurable, but the absent
indices above them can be deleted as part of a length shrink. Both length
write paths refused all sealed shrinks, even one over holes alone, and failed
to leave the partially shortened length after reaching an own index.

Assignment and `Object.defineProperty` now use the same boundary: the
highest present dense or mapped own index, not the element vector's end or
the current length. They remove absent tail places and, if that boundary
blocks the requested shrink, keep its index plus one and report refusal.
An attempted definition with `writable: false` preserves that attribute even
on partial failure. `Reflect.defineProperty` returns false instead of
throwing, including for a non-sealed mapped non-configurable index. Invalid
length descriptor attributes are refused without deleting indices.

Hole bookkeeping now clears a suffix by bit-vector words, not by walking a
possibly 2^32-1 logical length: a sparse array's absent tail costs constant
space and time in that length. No prototype properties count as own indices.

## Verification

* `make -j2 suite SUITE=tests/suites/1082-sealed-array-length.cpp` passes for
  dense and sparse holes, mapped accessors, partial failure, strict and
  reflective writes, length writability, invalid descriptors, methods and
  conversions that seal their own receiver.
* With baseline main at `/tmp/1082-watch/pm/litebird`, run
  `WATCH_STATE=/tmp/1082-watch WATCH_SANDBOX=$PWD TRY_LOT=$PWD/build/litebird bash tools/watch/try.sh tests/array/1082-array-length`.
  Chromium 158 and Node 22.22.3 agree on 2,000 lines; differences fall from
  271 to zero, none lost. `1082-length-matrix` has 15,876 lines, 1,534 to
  364 differences, 1,170 mended, none lost; `1082-length-descriptors` has
  576, 132 to zero, none lost; `1082-length-sparse` has 60, 60 to zero,
  none lost. Node agrees with Chromium on every answer. Previous phase 1069's
  three controls ask 4,524 answers, 64 mended and none lost.

## Still open

Other array-method and sparse-length faults in the neighbour matrix remain;
this change does not change species, `Proxy`, or general array-object
semantics. The assignment path's unrelated, pre-existing error messages remain
separately claimed by #1073.
