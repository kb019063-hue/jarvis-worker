# Phase 1025 — scalar products of CSS comparison functions

Phase 932 folds ordinary calculation terms, but `calc(min(10px, 2em) * 2)`
was stored as written; Chromium 158 and jsdom 31 both serialize it as
`calc(2 * min(10px, 2em))`. The code explicitly declined a non-unit
coefficient on an unresolved comparison function.

The folded serializer now handles an isolated `min()`, `max()` or `clamp()`
multiplied or divided by finite numbers: its arguments are folded by the
existing rules, the scalar factors combine, and the number is written first.
A factor of one still reduces to the function, while zero and negative factors
remain products. It does not collapse sums of functions or change computation
of their values. Non-finite and exponent-form coefficients remain as written.

## Verification

* `make -j2 suite SUITE=tests/suites/1025-calc-comparison-products.cpp`:
  one suite passes, including multiplication, division, zero, negative,
  nested factors, already-foldable px, and unchanged linear calculations.
* `python3 tools/conformance/compare_with_jsdom.py tests/computed/1025-calc-shared.html tests/computed/1025-calc-shared.js`:
  jsdom 82/196 equal before, 196/196 after. With a fresh main binary at
  `$WATCH_STATE/pm/litebird`, run
  `WATCH_SANDBOX=$PWD WATCH_STATE=/tmp/1025-watch TRY_LOT=$PWD/build/litebird bash tools/watch/try.sh tests/computed/1025-calc-shared`:
  Chromium 114 differences to 0, 114 mended and none lost.
* The separate `1025-calc-math` trial asks 560 declared and computed values:
  Chromium 270 to 156 differences, 114 mended and none lost; jsdom 280/560
  equal before and 394/560 after. `1025-calc-declarations` asks 371 varied
  declarations and controls: Chromium 252 to 102 differences, 150 mended,
  none lost; jsdom 92/371 to 221/371. `1025-calc-edge` asks 124 additional
  valid, invalid, nested and extreme expressions: Chromium 67 to 43
  differences, 24 mended, none lost. Run each through the same `try.sh`
  command with the appropriate page name.

## Boundaries

Products mixed into sums, sums of comparison functions, computed-style
resolution/clamping, invalid calculation rejection and division by zero remain
open. CSS-wide `var()` is a separate engine-wide task. Exponent formatting and
some multi-argument `min()` forms differ between the two references; this
change does not choose between them. No general math grammar or evaluated
value implementation is claimed.
