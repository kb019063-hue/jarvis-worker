# NumberFormat ignored signDisplay

## What was wrong

`new Intl.NumberFormat('en-US', {signDisplay: 'always'}).format(1)` returned
`"1"` rather than `"+1"`; `never` did not suppress a minus, invalid option
values were not refused, and `resolvedOptions()` omitted `signDisplay`.
`exceptZero` and `negative` also need to consider whether the formatted value
rounds to zero, not only whether the original double was negative.

## What changed

Phase 1360 validates and stores all five modes, reports the chosen mode, and
selects the sign using the rounded magnitude, distinguishing negative zero and
NaN. Non-finite values use the same currency and percent patterns as finite
numbers.

## Verification

The focused suite passes, and the Chromium trial (`tools/watch/try.sh
 tests/dom/1360-intl-number-sign`) measures 975 readings: 459 mended, LOST 0.
Node gives the same reference output. See [phase 1360](../phases/1360-intl-numberformat-sign-display.md).

## Still open

Other Intl.NumberFormat options, NumberFormat parts and additional locale
patterns remain outside this slice; [the Intl task](../tasks/1311-the-rest-of-intl.md)
records them.
