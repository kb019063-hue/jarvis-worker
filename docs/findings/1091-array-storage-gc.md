# Finding 1091: a large array could grow without arming automatic GC

Array elements are not heap cells, so the per-agent cell-allocation threshold
could remain quiet through substantial array-copy churn. The bounded 30-iteration
reproduction in `tests/array/1091-memory-churn.py` reached 354,784 KiB on the
unchanged build with no automatic collection; the explicit-collection control
was about 54 MiB. This is the same cause as the longer reproduction in task
1051, not a leak in `toReversed()` itself.

Phase 1091 charges array element growth approximately by powers of two to an
independent per-agent byte budget and requests a normal safe-point collection.
The first live-array-only threshold increased marking costs with 50 live
frames. The returned candidate weights all live cells as well as element
storage in its next threshold, trading some memory saving for less frequent
whole-heap marking. The original 300-iteration reproduction reached 76,072
KiB and 100 collections here. Results are machine-specific and do not prove a
universal memory bound.

The original candidate passed full regression, stress, oracle and focused
ASan/UBSan checks; these are being repeated after the threshold change. The
new liveness page loses no answers and the revised timings and limits are in
phase 1091. Other variable-sized storage, including properties, strings and
the hole bitmap, is still outside this accounting.
