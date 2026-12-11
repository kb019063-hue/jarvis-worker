# Phase 1072 — `splice` on a dense array keeps its places

- **Finding:** [1072 — The dense path of `splice` moved its holes from the wrong place and never wrote the length](../findings/1072-the-dense-path-of-splice-moved-its-holes-from-the-wrong-place.md)
- **Task:** [`splice` on a dense array loses a place, a hole or its length](../tasks/1051-splice-on-a-dense-array-loses-a-place.md) (row 1051)
- **Pull request:** `#1072`
- **Date:** 2026-12-11

## What changed

`Array.prototype.splice` has two paths. The standard's form — the one taken
when the receiver is not a dense array, or when its element vector is not its
length — reads the removed places through `Get`, moves the rest one place at a
time, and writes the receiver's `length` as `length - dropped + inserted`. The
dense path is the shortcut taken when the receiver's element vector is its whole
length: it moves the elements with a vector erase and insert, and tracks the
holes in a side bitmap beside them.

The dense path had two defects, both in `src/js/BuiltinsArray.cpp`:

1. **The holes shifted from the wrong place.** It shifted the hole bits from
   `start` by `delta` (the places inserted minus the places dropped), and only
   then cleared the holes of the removed range `[start, start + dropped)`. The
   holes that should move are the ones at and after `start + dropped`; the
   holes of the removed places should be dropped. Shifting from `start` carries
   a removed place's hole out of the range that is then cleared and lands it on
   an inserted item (growing), or brings a hole from above down into the cleared
   range where the clear then erases it (shrinking). The fix clears the removed
   holes first, then shifts from `start + dropped`.

2. **The receiver's `length` was never written.** The dense path ended with
   `fill_species_result(...)` and returned without writing `length`. An array
   whose length is its element count was right by accident; one whose `length`
   is its own entry (since Phase 288) kept the old one, so a later `push` wrote
   over a place `splice` had made. The fix writes `length - dropped +
   inserted` through `set_length_or_throw`, the same write the standard's form
   makes — including its refusal of a read-only `length`.

## Oracle

`tests/suites/1072-splice-on-a-dense-array-keeps-its-places.cpp` holds the five
programs the task names, each answered as Node v22.22.3 has it, and four
controls: a dense array with no hole, one whose hole is outside the removed
range (it must not move), one whose hole the removed range starts above (the
hole shifts down to where the removed place was), and one the inserted places
go around (the hole stays). The five answer the standard's way on the fixed code
and differently on the old — the suite fails at its first assertion when either
defect is put back.

## Verification

- `make -j1 suite SUITE=tests/suites/1072-splice-on-a-dense-array-keeps-its-places.cpp` — **PASSED**.
- With the fix reverted (the hole shift taken from `start`, and no length
  write), the same suite **fails** at its first assertion — the suite bites.
- The four existing suites that exercise `splice` — `1051`, `1027`, `1028`,
  `265`, `595` — all still **PASS**.
- No other file is touched.
