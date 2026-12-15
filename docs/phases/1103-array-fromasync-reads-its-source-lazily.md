# `Array.fromAsync` reads its source lazily

**Phase 1103, [finding 1103](../findings/1103-fromasync-never-yielded.md).**
`Array.fromAsync` ran its whole walk inside the call — every `next()`,
every element read, every mapper call — because its `await_value`
spun the event loop until the promise settled, which for an
already-settled promise returns at once. A mutation after the call
was never seen, and 4 test262 tests failed for the missing laziness.
The synchronous prefix was probed step by step in Node v22.22.3
before it was pinned: the iterator acquisition, the result's
construction, and the first `next()` call run in the call (for an
array-like, the length and the first element read), and every step
after that runs on the microtask queue.

## What changed

- The `fromAsync` installer (`src/js/BuiltinsArray.cpp`) walks with
  one continuation now, held in a shared walk state: each step
  subscribes to the promise it answered with `Promise::subscribe`,
  whose reaction runs as a microtask even when the promise is
  already settled — exactly what Await does. The continuation holds
  the walk weakly, so the last reaction frees it, and every
  subscribe roots the walk's values until its reaction has run.
- The close sites are unchanged (the mapper's call, the
  mapper-result await, the property definition, the k guard — never
  the source-step `?` operations), the yielded values are unchanged
  (`fromAsync` never awaits one; the sync path's awaiting stays the
  wrapper's), and every abrupt prefix step still rejects rather than
  throwing out of the call. An async iterator whose `next` is
  missing or not callable is now refused at capture, where the
  standard's GetMethod refuses it, instead of at the first call.
- The blocking wait survives only for the close path, which runs
  inside a step's continuation and must finish before the outer
  promise settles.

## Verification

- **test262, targeted:** `python3 tools/conformance/run_test262.py --binary
  before=/tmp/litebird-fa-base --binary now=build/litebird
  built-ins/Array/fromAsync` — **74 → 78 of 95, 4 gained, 0 lost**.
- **test262, whole suite:** the paired run over `annexB built-ins
  language` with frozen binaries reads **39,092 → 39,096 of 47,967
  (81.5%), 4 gained, 0 lost**: the same 4 (the set diff against the
  targeted run is empty). Recorded in `docs/metrics.json` (`make
  metrics` republishes `t262.full`).
- **Node v22.22.3 differential probes:** fifteen order and error
  cases through all three paths — sync iterable, async iterable,
  and array-like — covering the prefix's last synchronous act, the
  constructor and mapper timing, six abrupt prefix steps (all
  rejections), and the awaited-vs-raw value answers. The engine
  prints the same answers for every probe.
- **Unit suites:** new `tests/suites/1103-array-fromasync-reads-lazily.cpp`
  pins the lazy reads, the prefix order, the six rejecting prefix
  steps, and the value answers — and it is mutation-tested (a
  flipped expectation fails the suite through the failures array on
  signal 6). It passes alone and under `make -j2 asan-suite` with
  no ASan/UBSan findings. `make -j2 test`: all 998 suites pass,
  with 114/114 cross-origin checks.
- **Unmoved:** `make js-conformance` stays 1154/1158; `make
  dom-conformance` stays 678/678.
