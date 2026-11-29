# Phase 584 — Legacy Date numeric fields do not overflow

Finding 584. The legacy Date parser accumulated minutes, seconds and UTC
numeric offsets in signed `int` without checking the next digit. Long inputs
such as `Mar 5 2024 10:4294967296:00 GMT` triggered signed integer overflow;
on the baseline build the wrapped field was accepted as a timestamp. The
single-argument Date constructor and `Date.parse` both reach this code.

A shared checked digit accumulator now rejects a field before its value
exceeds `int`'s maximum. Its offset digit count uses `size_t`; leading zeroes
remain accepted regardless of count. Ordinary representable values keep the
existing parsing behavior and offset arithmetic. Legacy parsing is
implementation-defined: rejecting overlarge fields is an engine policy, not a
claim that all engines must parse legacy forms identically.

## Verification

- `python3 tools/conformance/verify_date_legacy_overflow.py --binary build/litebird-before-584`:
  **30/78** engine-policy checks passed on the baseline. After the change,
  `python3 tools/conformance/verify_date_legacy_overflow.py` gives **78/78**;
  Node agrees with the **8/8** ordinary-format controls. Node's results for
  oversized legacy seconds differ, so those policy checks are not presented
  as a Node conformance score.
- A targeted UBSan build of only `BuiltinsDate.cpp` linked with the normal
  remaining objects reported signed overflow in each of the baseline minute,
  second and offset examples using `4294967296`; the instrumented fixed file
  reports none and passes **78/78** policy checks. This is not a full
  sanitized build of the engine.
- `make -j2 test`: **613/613** engine suites and **114/114** cross-origin
  checks passed, including `tests/suites/584-date-legacy-overflow.cpp`.
- `TZ=UTC python3 tools/conformance/run_test262.py --jobs 2 --binary before=build/litebird-before-584 --binary after=build/litebird built-ins/Date`:
  pinned test262 **598/610 → 598/610**, no gained or lost tests.
- `python3 tools/conformance/verify_date_offset_ranges.py`: **784/784**;
  `python3 tools/conformance/verify_date_end_of_day.py`: **1,728/1,728**.
- `make js-conformance`: **1,154/1,158** corpus cases and **90/90** everyday probes.
- `python3 tools/ci/check_suites.py` and `python3 tools/ci/check_docs.py`: passed.

Other legacy grammar and ISO parser behavior, TimeClip, realms and Temporal
are outside this change. This does not assert that every parser path in the
engine is free of overflow.
