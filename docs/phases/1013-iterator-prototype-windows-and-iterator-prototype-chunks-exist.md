# `Iterator.prototype.windows` and `Iterator.prototype.chunks` exist

**Phase 1013, [finding 1013](../findings/1013-chunks-and-windows-were-undefined.md).**
`Iterator.prototype.chunks` and `Iterator.prototype.windows` were both
`undefined`, and 73 test262 tests failed for their absence. No engine
implements either yet — Chromium 158 and Node v22.22.3 both answer
`undefined` — so every behavior was read off the iterator-chunking
proposal's spec text (`tc39/proposal-iterator-chunking`, Stage 4) and the
tests' own `info` blocks before it was pinned.

## What changed

- Two `IteratorHelperData` kinds beside Map/Filter/Take/Drop/FlatMap/Concat/Zip/ZipKeyed
  (`src/js/BuiltinsIterator.cpp`), answering through the shared
  `%IteratorHelperPrototype%` `next`/`return` with a traced value buffer:
  - **Chunks** fills its buffer one step at a time and drains it into a
    fresh array per yield; a done step with a non-empty buffer flushes the
    short tail first. A `SuspendedYield` always resumes with an empty
    buffer, so the next step either starts a fresh chunk or finishes.
  - **Windows** keeps the last `size` values in its buffer, drops the
    first once full, and yields a copy per step so the buffer keeps
    sliding underneath. A done step yields the remainder only when the
    mode is `allow-partial` and the buffer is non-empty and smaller than
    the window — full windows are never followed by a trailing partial.
- One validator serves both sizes: an integral Number in 1..2^32-1 with
  no coercion (`valueOf`/`toString` objects are rejected without a call),
  off-type a `TypeError`, off-range a `RangeError`, and every failure
  closes the underlying iterator first. The undersized mode defaults to
  `"only-full"`, accepts only the two exact strings, and is examined —
  like both sizes — before `next` is read. Effect order is this, size,
  undersized, `next`.
- Both methods install on `%IteratorPrototype%` as non-constructible
  functions of length 1. Step abrupts propagate unclosed and complete the
  helper; natural exhaustion never calls `return`; `return` forwards to
  the underlying iterator until the helper completes.

## Verification

- **test262, targeted:** `python3 tools/conformance/run_test262.py --binary
  before=<main> --binary now=build/litebird --jobs 2
  built-ins/Iterator/prototype/chunks built-ins/Iterator/prototype/windows` —
  **9 → 82 of 82 (100%), 73 gained, 0 lost**, re-verified after every
  main merge. The 9 already passing pass vacuously on both trees (their
  `TypeError` assertions hold whether the method is missing or
  validating).
- **test262, whole suite:** the paired run over `annexB built-ins
  language` with frozen binaries reads **38,989 → 39,062 of 47,967
  (81.4%), 73 gained, 0 lost**: the same 73 (the set diff against the
  targeted run is empty). First measured 38,932 → 39,005 against main at
  `1ebde4db`, confirmed identical against main at `4e7f0229`; re-measured
  after the lander's re-merge onto main at `879df67` (past Phase 1008's
  includes/join), where the new main reads 38,989 and the merged tree
  39,062, the same 73 gained and 0 lost. Recorded in `docs/metrics.json`
  (`make metrics` republishes `t262.full`).
- **Unit suites:** new `tests/suites/1013-iterator-windows-and-chunks-
  exist.cpp` pins the shapes, grouping and sliding, both undersized
  modes, the no-coercion validation and effect order, close-on-failure
  with masking, forwarding and completion — and it is mutation-tested (a
  flipped chunk expectation fails the suite on signal 6). It passes alone
  and under `make -j2 asan-suite` with no ASan/UBSan findings. `make -j2
  test`: all 955 suites pass (942 with this phase's suite, plus main's
  thirteen — among them 1008's includes/join — all passing with it),
  with 114/114 cross-origin checks.
- **Unmoved:** `make js-conformance` stays 1154/1158; `make
  dom-conformance` stays 678/678.
