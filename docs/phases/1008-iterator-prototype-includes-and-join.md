# `Iterator.prototype.includes` and `Iterator.prototype.join` exist

**Phase 1008, [finding 1008](../findings/1008-iterator-prototype-lacked-includes-and-join.md).**
`Iterator.prototype.includes` and `Iterator.prototype.join` were both
`undefined`. Every edge case — `skippedElements` validation without coercion,
`-0` / `Number.MAX_SAFE_INTEGER` / `+Infinity`, `SameValueZero`, `ToString`
ordering before `next` lookup, `null`/`undefined` element handling, surrogate
concatenation, and normal vs. abrupt `IteratorClose` — was verified against
Chromium 158 via `tools/watch/chrome.sh` and the test262 corpus.

## What changed

- Added `Iterator.prototype.includes` (`length` 1, non-constructible via
  `js_define_method`) to `%IteratorPrototype%` in `src/js/BuiltinsIterator.cpp`:
  - Checks `IsObject(this)` (`require_object`) first.
  - Validates defined `skippedElements` with no `ToNumber` coercion
    (`TypeError` for non-`Number`, `NaN`, or non-integral finite numbers;
    `RangeError` for `< 0.0` or finite `> 9007199254740991.0`), calling
    `iterator_close_abrupt(obj)` before `GetIteratorDirect(obj)`.
  - Steps via `iterator_step_value`, skips until `skipped == to_skip`
    (`+Infinity` exhausts and returns `false` without closing), compares with
    `js_same_value_zero`, and calls `iterator_close_normal` before returning
    `true`.
- Added `Iterator.prototype.join` (`length` 1, non-constructible via
  `js_define_method`) to `%IteratorPrototype%` in `src/js/BuiltinsIterator.cpp`:
  - Checks `IsObject(this)` first, then uses `","` when `separator` is
    `undefined` or coerces via `js_to_js_string(separator)` inside a `try`
    block that runs `iterator_close_abrupt(obj)` before `get_iterator_direct(obj)`.
  - Steps via `iterator_step_value`, concatenates `separator` via
    `JsString::concat` for elements after the first, leaves `null` and
    `undefined` elements as `""`, and coerces other values via `js_to_js_string`
    with `iterator_close_abrupt(iterated.iterator)` on abrupt throw.

## Verification

- **test262, targeted (`includes` and `join`):**
  `python3 tools/conformance/run_test262.py --binary before=/tmp/litebird-1008-base --binary now=build/litebird --jobs 2 built-ins/Iterator/prototype/includes built-ins/Iterator/prototype/join`
  — **5 → 60 of 62 (96.8%), +55 gained, 0 lost**. The 2 remaining failures
  (`includes/skipped-elements-not-a-number.js` and
  `join/receiver-not-object.js`) fail to parse a `0n` BigInt literal
  identically on both binaries.
- **test262, `built-ins/Iterator`:**
  `python3 tools/conformance/run_test262.py --binary before=/tmp/litebird-1008-base --binary now=build/litebird --jobs 2 built-ins/Iterator`
  — **516 → 571 of 684 (83.5%), +55 gained, 0 lost**.
- **test262, whole suite (`annexB built-ins language`):**
  paired comparison against `1ebde4db5` (`/tmp/litebird-1008-base`) reads
  **38,932 → 38,987 of 47,967 (81.3%), +55 gained, 0 lost** (fail `8,972`,
  skip `8`); re-verified **38,987 pass** after merging `origin/main`
  (`53da8c9dc`). Default 21 directories stay **15,448 / 15,686 (98.5%), +0 / -0**.
  Recorded in `docs/metrics.json` (`make metrics`).
- **Chromium 158 differential probe:** 31-case harness run via
  `WATCH_SANDBOX="$PWD" tools/watch/chrome.sh` vs. `./build/litebird --run-script`
  matched line-for-line (`0` diff lines).
- **Unit suites & sanitizers:** new `tests/suites/1008-iterator-prototype-includes-and-join.cpp`
  (`iterator_prototype_includes_and_join`), plus `531` and `982`, pass under both
  `make -j2 suite` and `make -j1 asan-suite` (`build-asan`, ASan+UBSan) with `0`
  findings and flat GC cycle delta (`after == baseline`); `./build/litebird --gc-stress=42:4`
  passes; `make -j1 asan-js` passes **1153 / 1158** (`90/90` everyday probe, `0` crashes).
- **Full post-merge checks (`53da8c9dc` + Phase 1008):** `make -j2 test` passes
  **942 / 942** suites and **114 / 114** cross-origin checks; `make js-conformance`
  passes **1154 / 1158** (`90/90` everyday); `make dom-conformance` passes
  **678 / 678** (`68/68` everyday); `make url-conformance` passes **1188 / 1188**;
  `make wpt` passes **9570 / 9824** (`0` unlisted failures); `make diff-trees`
  passes **6000 / 6000**.
