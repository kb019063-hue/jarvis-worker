# Finding 1315 — deleting comments joined margin components

## What was wrong

Main `85b18812ebc906656fc9416cace8c8a724025f41` deletes comments in inline
parsed values, so `margin:1px/**/2px` becomes an invalid joined dimension.
Direct script writes also reject the comment-separated shorthand. The rule
scanner already inserts a space, creating a different result by parse door.
Both jsdom 31.0.0 and Chromium 158.0.0 accept separate components.

## What changed

[Phase 1315](../phases/1315-margin-comments.md) preserves top-level concrete
margin comment separators from source before escape decoding. A second
separator space survives hexadecimal escape termination. The existing
shorthand validation/expansion then handles the parts; mixed CSS-wide
keywords are rejected rather than accepted as individual sides, in both the
inline and separate computed FourSides expansion paths.

Strings/escaped delimiters are not comments. Nested-function comments,
unbalanced functions and pending variable token streams retain their
existing paths. No general tokenizer, layout or custom-property rewrite.

## Verification

- Dedicated suite: **157 declaration snapshots + 55 computed snapshots +
  five replacement checks + one quoted-comment control**. Fails on the base's first four-value cssText
  assertion; it also fails on the computed mixed-global case if only the
  computed-expansion guard is removed. Passes with both guards restored.
- Committed browser fixture: **259 snapshots**, reference agreement on all;
  base **122** differences, fixed **27**; **95 mended, LOST 0**, no standard
  exceptions or expectation-ledger edits.
- `make -j2 test`: **1,160 suites + 114 cross-origin checks**, all pass.
- Own isolated ASan/UBSan suite passes; full sanitizer/deep/fuzz is the
  landing lot's CI.
- Declaration/style-API/rule/computed/collection differential lanes pass
  unchanged ledgers with zero disagreements/unanswered/refusals. Plain
  conformance and tree/XML differential checks pass; phase has exact counts.
- The phase records replay commands, baseline failure and two-control cost
  measurements, including the intentional extra work on a formerly rejected
  commented margin.

No floor or README suite-count edit.

## Still open

The [parent declaration task](../tasks/847-a-declaration-list-parsed-and-serialised.md)
stays open. The fixture retains 27 existing boundary differences, recorded
in the [new comment-token task](../tasks/1315-comment-token-boundaries.md):
nested math, closed-sheet hex escapes, script EOF recovery, other properties,
custom token streams and pending-margin representation. None was newly lost.
