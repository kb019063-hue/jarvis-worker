# `Iterator.concat`, `Iterator.zip` and `Iterator.zipKeyed` exist

**Phase 982, [finding 982](../findings/982-concat-zip-and-zipkeyed-were-undefined.md).**
The joint-iteration statics were all `undefined`: `Iterator.concat`,
`Iterator.zip` and `Iterator.zipKeyed` did not exist, and 118 test262 tests
failed for their absence. Node v22.22.3 has none of the three either, so
every behavior was probed in Chromium 158 through
`tools/watch/chrome.sh` before it was pinned: input validation, laziness,
mode handling, `return` forwarding, abrupt-completion closing.

## What changed

- Three `IteratorHelperData` kinds beside Map/Filter/Take/Drop/FlatMap
  (`src/js/BuiltinsIterator.cpp`), all answering through the shared
  `%IteratorHelperPrototype%` `next`/`return`:
  - **Concat** checks every argument at call time — an object with a
    callable `@@iterator` method, read once — and opens each source only
    when its turn comes. A done source is left behind, never closed; an
    abrupt from opening or stepping propagates as is and completes the
    helper.
  - **Zip** reads the options (`mode`, then `padding` only for longest),
    opens the outer iterator and consumes it to exhaustion at call time,
    flattening each element the moment it is read. Shortest completes at
    the first done inner; longest pads exhausted slots (positional pulls,
    one per inner, closing a longer padding) and never steps an exhausted
    inner again; strict throws on the first length mismatch.
  - **ZipKeyed** snapshots every own key — strings in `[[OwnPropertyKeys]]`
    order, symbols after — re-examines each key's enumerability at visit
    time, skips `undefined` values without opening anything, and reads one
    cached padding `[[Get]]` per opened key in longest mode. Results are
    fresh null-prototype objects with default attributes.
- Every close runs the inners in reverse index order, skipping exhausted
  inners (and the one whose own step threw): throw-completion closes
  swallow and keep the original abrupt, normal closes let the first throw
  win. A `return()` before the first `next()` completes the helper
  *before* closing, so reentrant calls from the close answer done; after
  a yield the close runs under `executing` and they throw. The older
  helper kinds keep their old state machine.
- The statics install on the `Iterator` constructor as non-constructible
  functions with lengths 0, 1 and 1.

## Verification

- **test262, targeted:** `python3 tools/conformance/run_test262.py --binary
  before=/tmp/litebird-982-base --binary now=build/litebird --jobs 2
  built-ins/Iterator/concat built-ins/Iterator/zip
  built-ins/Iterator/zipKeyed` —
  **4 → 103 of 122 (84.4%), 99 gained, 0 lost**. The 19 left fail
  identically on both trees: fourteen files mention a `123n` BigInt
  literal and never parse, five need a `Proxy` the engine does not have.
- **test262, whole suite:** the paired run over `annexB built-ins
  language` with frozen binaries reads **38,700 → 38,799 of 47,967
  (80.9%), 99 gained, 0 lost**: the same 99 (the set diff against the
  targeted run is empty). Re-measured after merging main to `a01367e8`:
  the new main reproduces the 38,700 baseline to the test and the merged
  tree reads 38,799, the same 99 gained and 0 lost. Recorded in
  `docs/metrics.json` (`make metrics` republishes `t262.full`).
- **Chromium 158 differential probes** (`/tmp/cr/probe8.js`,
  `probe9.js`, `probe10.js`): longest never re-steps an exhausted inner
  and closes nothing on natural completion;Concat leaves done sources
  unclosed; exhausted zipKeyed keys stay present; padding `[[Get]]`
  happens once per opened key at call time. The engine prints the same
  logs for every probe.
- **Unit suites:** new `tests/suites/982-iterator-concat-zip-and-
  zipkeyed-exist.cpp` pins the shapes, the lazy/eager split, the three
  modes, per-key padding, both close states and GC cycle reclamation,
  and passes alone and under `make -j2 asan-suite` with no ASan/UBSan
  findings. `make -j2 test`: all 926 suites pass (921 with this phase's
  suite, plus main's five — 930, 956, 966, 970, 974 — all passing with
  it), with 114/114 cross-origin checks.
- **Unmoved:** `make js-conformance` stays 1154/1158; `make
  dom-conformance` stays 678/678.
