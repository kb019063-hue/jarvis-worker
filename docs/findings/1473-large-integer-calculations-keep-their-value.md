# Finding 1473: a rounded declaration was also the computed value

Task: [a calculated number with a repeating fraction prints seventeen digits](../tasks/1267-a-calculated-number-with-a-repeating-fraction-prints-seventeen-digits.md). Phase: [1473](../phases/1473-large-integer-calculations-keep-their-value.md).

## What was wrong

The declaration store used the same folded string for CSSOM and computed style. Keeping `calc(1234567)` intact gave the right computed value but the wrong public spelling. Writing six digits would instead make `getComputedStyle` read `1234570`. The same problem affected fractional inputs: Chromium writes `calc(1.23457e+06)` for both `calc(1234567.4)` and `calc(1234567.6)`, but computes `1234567` and `1234568` respectively.

## What changed

The integer-property store now retains a round-tripping spelling near the six-digit boundary; only public serialization uses six significant digits. Inline CSSOM writes keep a rare exact snapshot beside the public style attribute so the two cascades and clones use the original value. A changed attribute invalidates that snapshot; a same-text assignment does not. Stylesheet CSSOM edits preserve the exact spelling internally. The JS cascade parses that snapshot as an inline declaration list, keeping semicolons inside custom-property blocks (Phase 1453). The layout resolver leaves `z-index` math to its integer branch rather than the length substitution, which would reject a pure number once length quotients are typed and would truncate a fraction. Plain integer tokens still serialize with their own digits, and dimension quotients keep their division in public text: `calc(2px / 1px)` is not folded to `calc(2)` (Phase 1475).

## Verification

Chromium 158.0.0 and the reconstructed baseline were compared with `tools/watch/try.sh`: 42 focused lines, 34 differing on `main`, 0 with this change, 34 mended and 0 lost. The committed suite passes with:

```text
make suite SUITE=tests/suites/1473-large-integer-calculations-keep-their-value.cpp
one_suite: 1 suite(s) passed, each alone: large_integer_calculations_keep_their_value
```

## What is still open

Nothing remains for this finding. The earlier, separate browser storage limits for `column-count` and `orphans`, and `order`'s computed serialization, are unchanged.
