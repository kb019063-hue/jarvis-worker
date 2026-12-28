# Phase 1473: large integer calculations keep their value

Task: [a calculated number with a repeating fraction prints seventeen digits](../tasks/1267-a-calculated-number-with-a-repeating-fraction-prints-seventeen-digits.md), the remaining integer-calculation case from Phase 1284. Finding: [1473](../findings/1473-large-integer-calculations-keep-their-value.md).

## What was wrong

A static calculation in an `<integer>` property is public CSSOM text and an internal number. Phase 1284 made an integral calculation keep all its digits so that `z-index: calc(1234567)` computed `1234567`. Chromium 158.0.0 instead writes `calc(1.23457e+06)` and still computes `1234567`. Fractions above a million also lost precision: `calc(1234567.4)` and `calc(1234567.6)` both computed `1234570` here, while Chromium computes `1234567` and `1234568` respectively. The public spelling is identical for those two inputs.

## What changed

- `calc_exact_num_text` in `include/litebird/css/Calc.hpp` writes the shortest spelling that round-trips a double. Integer-property normalization keeps it around the six-digit boundary; `calc_num_text` remains the six-digit public writer.
- `src/js/DomStyleBindings.cpp` now applies the public writer when reading a declaration, serializing `cssText` or a rule, and when returning `removeProperty`. The declaration store keeps the original value; stylesheet CSSOM edits retain it when reserializing their internal declarations. Plain integer tokens are unchanged, and dimension quotients keep their division in public text (Phase 1475): `calc(2px / 1px)` is a number but is not folded to `calc(2)`.
- `Element` keeps a rare snapshot of the public inline style text and its exact version. The snapshot survives a same-text attribute write and a node clone, but a different attribute write or removal clears it. The JS cascade and `StyleResolver` read the exact snapshot, so computed style and layout use the same value without exposing it through `getAttribute`. The JS cascade also uses the inline declaration-list parser so custom-property blocks keep their semicolons (Phase 1453). The layout resolver leaves `z-index` math to its integer branch instead of converting it to a length; otherwise a pure number is rejected once length quotients are typed, and a fraction can be truncated.

## Verification

Chromium 158.0.0 was read through `tools/watch/chrome.sh`. The focused trial covers setters, `cssText`, stylesheet rules, clones, raw and changed attributes, large positive and negative values, fractions, `min`/`max`/`clamp`, clamping and plain-token controls:

```text
TRY_LOT=build/litebird bash tools/watch/try.sh build/int-calc-probe/trial
trial: 42 lines; differ from the browser: main 34, with it 0; mended 34, LOST 0
```

The reproducible unit suite is:

```text
make suite SUITE=tests/suites/1473-large-integer-calculations-keep-their-value.cpp
one_suite: 1 suite(s) passed, each alone: large_integer_calculations_keep_their_value
```

## What is still open

The separate `order` computed serialization and Chromium's storage limits for `column-count` and `orphans` were already documented by earlier phases and are not changed. The task's own remaining case is fixed.
