# `Iterator.prototype[Symbol.dispose]` exists

**Phase 1062, [finding 1062](../findings/1062-iterator-had-no-dispose.md).**
`Iterator.prototype[Symbol.dispose]` was `undefined`, and 6 test262
tests failed for its absence. Every behavior was probed in Chromium 158
through `tools/watch/chrome.sh` before it was pinned: receiver
coercion, `return` lookup, the unchecked result, abrupt propagation.

## What changed

- One `@@dispose` method on `%IteratorPrototype%`
  (`src/js/BuiltinsIterator.cpp`), beside the `[Symbol.iterator]`
  install: `RequireObjectCoercible` on the receiver (nullish is a
  `TypeError`, other primitives pass through), `GetMethod("return")`
  (missing or nullish answers `undefined`, non-callable is a
  `TypeError`), a call with no arguments, and `undefined` — without
  ever checking the result for objectness, where `iterator_close_normal`
  would throw. Helpers, generators and array iterators inherit it
  together.
- The method installs with the `[Symbol.iterator]` shape: name
  `"[Symbol.dispose]"`, length 0, writable, non-enumerable,
  configurable.

## Verification

- **test262, targeted:** `python3 tools/conformance/run_test262.py --binary
  before=/tmp/litebird-next2-base --binary now=build/litebird --jobs 2
  built-ins/Iterator/prototype/Symbol.dispose` —
  **0 → 6 of 6 (100%), 6 gained, 0 lost**.
- **test262, whole suite:** the paired run over `annexB built-ins
  language` with frozen binaries reads **39,079 → 39,085 of 47,967
  (81.5%), 6 gained, 0 lost**: the same 6 (the set diff against the
  targeted run is empty). First measured 39,078 → 39,084 against main
  at `10e357f`; re-measured after merging main to `613d7334`, where
  the new main reads 39,079 and the merged tree 39,085, the same 6
  gained and 0 lost. Recorded in `docs/metrics.json` (`make
  metrics` republishes `t262.full`).
- **Chromium 158 differential probe** (`/tmp/crd/probe.js`): typeof,
  name, length, prototype, the zero-argument call, nullish and
  non-callable `return`, the accepted primitive result, nullish and
  primitive receivers, abrupt propagation, disposal of a live generator.
  The engine prints the same answers for every probe.
- **Unit suites:** new `tests/suites/1062-iterator-prototype-symbol-
  dispose-exists.cpp` pins the shape, inheritance, forwarding, coercion
  and the unchecked result — and it is mutation-tested (a flipped
  `length` expectation fails the suite through the failures array on
  signal 6). It passes alone and under `make -j2 asan-suite` with no
  ASan/UBSan findings. `make -j2 test`: all 974 suites pass (973 with
  this phase's suite, plus main's 1046, passing with it), with 114/114
  cross-origin checks.
- **Unmoved:** FILL
