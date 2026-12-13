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
is the larger of 16 MiB and an estimate of everything the agent must mark:
live array-place bytes plus 640 units per array-marked cell and 4,096 per
other cell. These weights are empirical mark-work allowances, not measurements
of the memory the cells occupy. Including non-array cells matters when frames
or other costly roots stay alive. The byte-budget estimate saturates rather than overflowing.
The existing cell budget is independent. As before, an armed request is served at
a safe point, not while an array is half built; stress mode supersedes both.

The element container retains its heap and owner agent, including through the
mutable array-elements accessor. A C++ copy of the container is detached from
that heap so that it may outlive it. This is allocation-pressure accounting,
not a byte-accurate accounting of the allocator.

## Verification

`python3 tests/array/1091-memory-churn.py --iterations 300` gave 76,072 KiB,
100 automatic collections and `f 100001`; the original task recorded
2,964 MB without an automatic collection. RSS is a Linux per-child peak, not a
heap-byte count, and the two measurements are not an identical machine run.

Lander returned the first candidate on time: with 50 frames alive its six
array-work rows took 8,542 ms against 4,589 on main; its original policy
accounted live array bytes but not the rest of the mark graph. The returned
121-line `gc` page lost nothing. The revised budget is tested using that page
and the exact timing scripts in `tests/array/1091-landing-{gc,frames,time}`.
The page again has zero lost: three suspended-generator lines differ from the
browser on both builds. In three alternating pinned runs against the local
5da8354 baseline, the six 50-frame rows had median sums of 4,449 ms on main
and 4,601 ms here; the kept-then-churn row was 2,747 versus 2,907 ms. The
first-script peak was 1,435,284 versus 1,080,396 KiB, and the frame-script
peak 515,356 versus 425,164 KiB. These are bounded samples, not a general
performance or memory bound.

`make suite SUITE=tests/suites/1091-array-storage-gc.cpp` passed the revised
budget's worker, live-cell, live-array-cell, disabled-policy, detached-copy
and many-short-arrays checks. The previous head passed the focused
ASan/UBSan suite, 998 engine suites, 114 cross-origin checks, all prescribed
conformance, WPT (9,570/9,824; zero unlisted failures), `diff-trees`,
`diff-xml`, fuzz, and fourteen selector/CSSOM/DOM differential ledgers.
Its full GC stress agreed on 1,189 JS cases (73 excluded) and 678 DOM cases
at interval 1, serving 155,083 and 7,332 collections; its GC oracle passed.
Those checks are being repeated for the revised budget.

## What remains open

This estimates element places, not `std::deque` allocator overhead, hole
bitmaps, property maps, strings, or any other variable-sized native storage.
No fixed resident-memory ceiling is claimed: collection also waits for the
next safe point, and live arrays must remain live. Deliberately treating the
container as its `std::deque` base can bypass its reporting methods.
