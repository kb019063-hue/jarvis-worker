# Phase 1091: array storage requests automatic collection

## What was wrong

Automatic GC counted cells but not array elements. Repeatedly copying a large
array could use gigabytes while allocating too few cells to reach its safe-point
threshold (task 1051). Explicit `gc()` reclaimed the same garbage.

## What changed

Array element storage reports growth to its owning agent's byte budget. To
avoid a lock per element, the charged size is the largest power of two no
larger than the number of places: every nonempty store contributes at least
half its places. A growth reports the difference between those estimates; a
shrink does not subtract allocation traffic. After a collection the byte budget
is the larger of 16 MiB and the surviving agent's array-place bytes, so a
large live set does not cause a collection after every small change. The
existing cell budget is independent. As before, an armed request is served at
a safe point, not while an array is half built; stress mode supersedes both.

The element container retains its heap and owner agent, including through the
mutable array-elements accessor. A C++ copy of the container is detached from
that heap so that it may outlive it. This is allocation-pressure accounting,
not a byte-accurate accounting of the allocator.

## Verification so far

`python3 tests/array/1091-memory-churn.py` on this sandbox and 30 iterations:
main 354,784 KiB, zero automatic collections; this change 66,404 KiB, ten.
Both give `f 100001`. The `--manual` control gave 53,932 KiB and 30 manual
collections. These are OS peak RSS values on Linux, not heap byte counts.

`make suite SUITE=tests/suites/1091-array-storage-gc.cpp` passed, including
large live stores, a worker's request not reaching the main agent, and a
container copy that outlives its source heap. `tools/watch/try.sh` on
`tests/array/1091-collection-neighbours` produced 14 lines with zero lost
against Chromium 158; Node agreed. The same page under seed `1091:16` stress
reached its end with identical output and 21 stress collections.

Full verification and the focused sanitizer run are pending; this is a draft.

## What remains open

This estimates element places, not `std::deque` allocator overhead, hole
bitmaps, property maps, strings, or any other variable-sized native storage.
No fixed resident-memory ceiling is claimed: collection also waits for the
next safe point, and live arrays must remain live. Deliberately treating the
container as its `std::deque` base can bypass its reporting methods.
