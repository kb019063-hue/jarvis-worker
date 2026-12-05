# A logical margin and a logical padding compute no physical partner

**Done in Phase 809** ([phase](../phases/809-logical-margins-and-padding-map-to-physical-computed-sides.md),
[finding](../findings/809-logical-margin-and-padding-aliases-share-computed-sides)).
Phase 806's computed-style differential found logical margin and padding
longhands whose mapped physical computed values stayed at `0px`. Phase 789
mapped logical insets in `horizontal-tb`; it did not cover these properties.

Phase 809 maps the margin and padding longhands in both directions for
`horizontal-tb`, `vertical-rl`, `vertical-lr`, `sideways-rl` and `sideways-lr`,
with inline sides following `direction`. Logical-only values appear on their
physical partners, physical-only values appear under their logical names, and
both names return the same winner when both spellings are declared. Source
order, specificity and `!important` follow the cascade; physical `margin` and
`padding` shorthands also participate through their expanded sides. Missing
longhands and declared unitless zero compute to `0px`.

jsdom 31.0.0 and Chromium 158.0.8127.0 agree on the five modern modes in both
directions, and on the alias-conflict probes. Chromium also supplied the
mapping for the older accepted SVG writing-mode keywords; jsdom refuses those
legacy computed-style cases, so they are not claimed as a two-reference
agreement. This is computed-style mapping only and changes no layout behavior.

**Still open in this family:** `margin-block`, `margin-inline`, `padding-block`
and `padding-inline` are not expanded into their computed longhands. That
separate measured gap is tracked in
[`809-logical-margin-padding-shorthands-do-not-expand.md`](809-logical-margin-padding-shorthands-do-not-expand.md).

## Files

`src/js/DomStyleBindings.cpp`,
`tests/suites/809-logical-margins-and-padding-compute-their-physical-partners.cpp`,
`tests/computed/ledger.txt`.

## Described in

[Phase 806](../phases/806-a-computed-style-differential.md),
[Finding 806](../findings/806-what-three-implementations-answer.md),
[Phase 789](../phases/789-logical-insets-compute-their-physical-partners.md),
CSS Logical Properties and Values 1 §2.2, CSS Writing Modes 4, CSS Cascade 5.

## Verification

```
make -j2 suite SUITE=tests/suites/809-logical-margins-and-padding-compute-their-physical-partners.cpp
one_suite: 1 suite(s) passed, each alone: logical_margins_and_padding_compute_their_physical_partners
```

The Phase 809 write-up records the two-reference measurement, the complete
mode/direction table, and the remaining shorthand finding. The computed-style
ledger now records 95 disagreements, down from the original 193.
