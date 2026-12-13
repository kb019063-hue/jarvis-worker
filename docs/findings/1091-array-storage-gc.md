# Finding 1091: a large array could grow without arming automatic GC

Array elements are not heap cells, so the per-agent cell-allocation threshold
could remain quiet through substantial array-copy churn. The bounded 30-iteration
reproduction in `tests/array/1091-memory-churn.py` reached 354,784 KiB on the
unchanged build with no automatic collection; the explicit-collection control
was about 54 MiB. This is the same cause as the longer reproduction in task
1051, not a leak in `toReversed()` itself.

Phase 1091 charges array element growth approximately by powers of two to an
independent per-agent byte budget and requests a normal safe-point collection.
Its live-array-based next threshold avoids repeated collections as a live
array grows. The same bounded trial reached 66,404 KiB and ten collections;
results are machine-specific and do not prove a universal memory bound.

The focused normal suite and the browser/stress neighbour page passed. The
sanitizer and full regression runs remain pending while this pull request is a
draft. Other variable-sized storage, including properties, strings and the
hole bitmap, is still outside this accounting.
