# `take` and `drop` refuse a limit above `MAX_SAFE_INTEGER`

**Phase 1088, [finding 1088](../findings/1088-take-and-drop-had-no-upper-limit.md).**
`take` and `drop` accepted any non-negative limit, and 6 test262 tests
failed for the missing upper cap. The boundary was probed value by
value in Chromium 158 through `tools/watch/chrome.sh` before it was
pinned: `MAX_SAFE_INTEGER` valid, everything finite above it refused,
`Infinity` exempt, the cap read before truncation.

## What changed

- One clause in the shared `validate_limit_or_close`
  (`src/js/BuiltinsIterator.cpp`), after the `NaN` and negative
  checks: a finite `ToNumber` result above 2^53 - 1 closes the
  underlying iterator and throws `RangeError`. Because the cap reads
  the untruncated number, `2^53 - 0.5` is refused though it truncates
  to `MAX_SAFE_INTEGER`; because `Infinity` is not finite, it stays
  unbounded and the kernels' existing `isfinite` guards carry it.
- The 531 suite's two pins of the old behavior
  (`tests/suites/531-iterator-helpers.cpp`) now assert the `RangeError`
  for `MAX_SAFE_INTEGER + 1` and the yielded-all answers for
  `MAX_SAFE_INTEGER` itself.

## Verification

- **test262, targeted:** `python3 tools/conformance/run_test262.py --binary
  before=/tmp/litebird-td-base --binary now=build/litebird --jobs 2
  built-ins/Iterator/prototype/take built-ins/Iterator/prototype/drop` —
  **65 → 71 of 71 (100%), 6 gained, 0 lost**.
- **test262, whole suite:** the paired run over `annexB built-ins
  language` with frozen binaries reads **39,085 → 39,091 of 47,967
  (81.5%), 6 gained, 0 lost**: the same 6 (the set diff against the
  targeted run is empty). Recorded in `docs/metrics.json` (`make
  metrics` republishes `t262.full`).
- **Chromium 158 differential probe** (`/tmp/crd2/probe.js`): twenty
  boundary values through both methods, plus `take(Infinity)` and
  `drop(MAX_SAFE_INTEGER)` end to end. The engine prints the same
  answers for every probe.
- **Unit suites:** new `tests/suites/1088-take-and-drop-refuse-a-limit-
  above-max-safe-integer.cpp` pins the cap, the untruncated read, the
  `Infinity` exemption, the unchanged older acceptances and refusals,
  and effect order with close-on-failure at the cap — and it is
  mutation-tested (a flipped drop expectation fails the suite through
  the failures array on signal 6). It passes alone and under `make -j2
  asan-suite` with no ASan/UBSan findings. `make -j2 test`: all 988
  suites pass, with 114/114 cross-origin checks.
- **Unmoved:** `make js-conformance` stays 1154/1158; `make
  dom-conformance` stays 678/678.
