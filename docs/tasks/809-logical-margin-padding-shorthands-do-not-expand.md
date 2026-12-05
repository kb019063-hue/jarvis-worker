# Logical margin and padding shorthands do not populate their computed longhands

Found while verifying the longhand partner mapping in Phase 809
([phase](../phases/809-logical-margins-and-padding-map-to-physical-computed-sides.md),
[finding](../findings/809-logical-margin-and-padding-aliases-share-computed-sides)).
This is a separate shorthand-expansion gap; Phase 809 leaves it open.

jsdom 31.0.0 and Chromium 158.0.8127.0 agree that
`margin-block: 5px 6px` supplies `margin-block-start: 5px` and
`margin-block-end: 6px`, and that `padding-block: 15px 16px` supplies its two
padding longhands. They also agree on `margin-inline` and `padding-inline`, in
both LTR and RTL. Litebird echoes the shorthand text but leaves the affected
longhands at `0px`, so a computed physical shorthand is incomplete too. The
same mismatch occurs with `margin-block` and `padding-block` in `vertical-rl`.

## Still open

Expand `margin-block`, `margin-inline`, `padding-block` and `padding-inline`
into their logical longhands for declaration parsing and CSSOM computed values.
Then verify that the mapped physical partners use the writing mode and
`direction` already covered by Phase 809. Do not change the Phase 809
longhand/cascade behavior while adding the shorthand expansion.

## Files

`src/js/DomStyleBindings.cpp`,
`tests/suites/809-logical-margin-padding-shorthands-do-not-expand.cpp`.

## Described in

CSS Logical Properties and Values 1 §2.2; the Phase 809 reference probes in
jsdom 31.0.0 and Chromium 158.0.8127.0.

## Note

The four shorthand probes, including LTR/RTL inline cases and a vertical block
case, are written to `/tmp/phase809-logical-shorthands.html` and
`/tmp/phase809-logical-shorthands.js` in the originating workspace. Their
engine/reference output is summarized in Finding 809; this task adds no fix or
regression suite yet.
