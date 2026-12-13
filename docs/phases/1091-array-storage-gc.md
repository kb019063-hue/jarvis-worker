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

## Verification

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

`python3 tests/array/1091-memory-churn.py --iterations 300` gave 76,100 KiB,
100 automatic collections and `f 100001`; the original task recorded
2,964 MB on main. Ten alternating isolated timings of 400,000 pushes gave
median 0.3080 s on main and 0.3113 s here; 200,000 three-element literals
were 0.2902 s and 0.2960 s. These measurements are not universal bounds.

`make test` passed 998 suites and 114 cross-origin checks. The HTML, JS, DOM,
URL and XML conformance, WPT (9,570/9,824, zero unlisted failures),
`diff-trees`, `diff-xml`, and `fuzz` passed. Fourteen selector, CSSOM and DOM
three-engine differential lanes passed their ledgers; computed style retained
its two listed disagreements. `make verify-gc-stress-full` agreed on 1,189 JS
cases (73 excluded) and 678 DOM cases at interval 1, with 155,083 and 7,332
collections, respectively. `make gc-oracle` passed, retaining the named live
objects and reclaiming cycles. `make -j2 asan-suite
SUITE=tests/suites/1091-array-storage-gc.cpp` passed on the expanded suite.

## What remains open

This estimates element places, not `std::deque` allocator overhead, hole
bitmaps, property maps, strings, or any other variable-sized native storage.
No fixed resident-memory ceiling is claimed: collection also waits for the
next safe point, and live arrays must remain live. Deliberately treating the
container as its `std::deque` base can bypass its reporting methods.
