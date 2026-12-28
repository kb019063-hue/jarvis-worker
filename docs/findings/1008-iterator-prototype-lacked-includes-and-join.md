# `Iterator.prototype.includes` and `Iterator.prototype.join` were `undefined`

**Finding 1008, Phase 1008.** Neither `Iterator.prototype.includes` nor
`Iterator.prototype.join` existed on `%IteratorPrototype%` (both were
`undefined`), failing 57 of the 62 tests across
`built-ins/Iterator/prototype/{includes,join}` in the pinned test262 corpus
(only the 5 tests checking missing receivers or already-passing descriptors
did not fail for absence). Node v22.22.3 predates both methods and returns
`undefined`, so Chromium 158 (`tools/watch/chrome.sh`) and the spec prose
in the test262 `info` blocks served as the differential oracle.

Three spec invariants separate a conforming implementation from a naive loop:

1. **Argument validation and coercion run before `GetIteratorDirect(O)` and
   close the underlying receiver on error.** In `includes(searchElement,
   skippedElements)`, a defined `skippedElements` is never `ToNumber`-coerced:
   non-`Number` values, `NaN`, and non-integral finite numbers throw
   `TypeError`, while values `< -0` (including `-Infinity`) and finite values
   `> Number.MAX_SAFE_INTEGER` throw `RangeError` (`-0` and `+Infinity` are
   valid). In `join(separator)`, a non-`undefined` `separator` runs
   `ToString(separator)` before reading `next`. Any abrupt completion in those
   steps invokes `IteratorClose(iterated, ThrowCompletion)` (`iterator_close_abrupt`),
   ignoring errors from `return` so the original error wins.
2. **Matching vs. exhaustion vs. step errors in `IteratorClose`.** `includes`
   compares unskipped elements with `SameValueZero` (`NaN` matches `NaN`, `+0`
   matches `-0`, objects and Symbols match strictly by identity) and calls
   `iterator_close_normal` when returning `true`, propagating any error from
   `get return`, calling `return`, or a non-object return result. Exhaustion
   (including `skippedElements = +Infinity`) and abrupt completions from
   `get next` / `next()` / `.done` / `.value` do not close the iterator.
3. **`join` nullish formatting and UTF-16 concatenation.** `join` maps yielded
   `null` and `undefined` values to `""` without running `ToString`, while
   inserting `separator` between adjacent elements and preserving lone UTF-16
   surrogate halves via `JsString::concat(result, js_to_js_string(value))`
   (closing the iterator via `iterator_close_abrupt` if element string
   coercion throws).

The two tests still failing in `built-ins/Iterator/prototype/{includes,join}`
after this fix (`skipped-elements-not-a-number.js` and
`receiver-not-object.js`) parse a `0n` BigInt literal (`SyntaxError: BigInt
literals are not supported`), failing identically before and after.
