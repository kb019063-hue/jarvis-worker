# Phase 809 — logical margins and padding map to physical computed sides

Phase 806's computed-style differential found logical margin and padding
longhands whose mapped physical computed values stayed at `0px`. Phase 789
mapped logical insets in `horizontal-tb`; it did not measure vertical inset
mapping. Phase 809 closes the margin/padding longhand and logical-axis
shorthand gaps in CSSOM computed values, without changing layout.

## What both references answer

The same declarations were measured in jsdom 31.0.0 and Chromium
158.0.8127.0. They agree for logical-only and physical-only declarations in
both directions across the five modern writing modes and both directions. In
the table, each pair is the physical `start/end` side for the block or inline
axis:

| writing mode | block start/end | inline start/end, `direction:ltr` | inline start/end, `direction:rtl` |
| :--- | :--- | :--- | :--- |
| `horizontal-tb` | top / bottom | left / right | right / left |
| `vertical-rl` | right / left | top / bottom | bottom / top |
| `vertical-lr` | left / right | top / bottom | bottom / top |
| `sideways-rl` | right / left | top / bottom | bottom / top |
| `sideways-lr` | left / right | bottom / top | top / bottom |

A logical-only longhand supplies its mapped physical computed value; a
physical-only longhand supplies the reverse logical computed value. The
logical declaration still computes through its logical spelling. Missing
margin and padding longhands compute to `0px`, and a declared unitless zero
also serializes as `0px`. The physical `margin` and `padding` shorthands are
assembled from the mapped physical sides.

The references also agree that `margin-block`, `margin-inline`,
`padding-block` and `padding-inline` expand to their logical start/end
longhands. One value supplies both sides; two values supply start then end.
Those logical values map to physical sides through the same writing-mode and
direction table. For example, in horizontal LTR, `margin-block: 5px 6px`
computes `margin-top: 5px`, `margin-bottom: 6px` and physical `margin` as
`5px 0px 6px`; `margin-inline: 7px 8px` gives left `7px`, right `8px` and
`margin` as `0px 8px 0px 7px`. In `vertical-rl`, `padding-block: 15px 16px`
gives right `15px` and left `16px`.

When physical and logical spellings name one side, both references return the
winning cascaded value through either spelling. Inline declaration order and
stylesheet source order choose the later declaration at equal cascade
priority; a more specific declaration and `!important` retain their normal
cascade precedence. Physical `margin` or `padding` shorthands also participate
through their expanded physical longhands.

The older SVG writing-mode keywords already accepted by this engine were
measured separately in Chromium: `lr`, `lr-tb`, `rl` and `rl-tb` serialize as
`horizontal-tb`; `tb` and `tb-rl` serialize as `vertical-rl`. The mapping uses
those corresponding sides. jsdom 31 throws `TypeError: Cannot read properties
of undefined (reading '0')` while computing any of these legacy values, so
those cases have Blink evidence only; the modern modes above are the
cross-checked cases.

## What changed

`computed_longhand` derives the physical/logical partner from computed
writing mode and direction for all five modern modes (and the accepted legacy
aliases). Per-entry application order preserves the cascade winner across
logical and physical spellings, including values expanded from physical
shorthands.

The stylesheet and inline declaration paths now expand the four logical-axis
shorthands to their two logical longhands. Their computed shorthand values are
assembled from those computed logical longhands, so physical partners and
alias winners are reflected in the result. `CSSStyleDeclaration` shorthand
writes and serialization use the same pair expansion. The change is CSSOM-only:
no layout positioning, box sizing or used values are changed. Logical inset
mapping remains a separate path.

## Regression suites

`tests/suites/809-logical-margins-and-padding-compute-their-physical-partners.cpp`
covers logical-only and physical-only declarations for all five modern modes
in LTR and RTL, horizontal RTL controls, empty and zero values, inline and
stylesheet alias conflicts, specificity and importance, physical shorthand
conflicts, and two legacy writing-mode controls.

`tests/suites/809-logical-margin-padding-shorthands-do-not-expand.cpp` covers
all four logical-axis shorthands, one- and two-value forms, horizontal LTR/RTL,
`vertical-rl` and `vertical-lr`, physical partners, stylesheet and inline
declarations, CSSStyleDeclaration writes, alias order, and `!important`.

## How it was verified

```
make -j2 suite SUITE=tests/suites/809-logical-margins-and-padding-compute-their-physical-partners.cpp
one_suite: 1 suite(s) passed, each alone: logical_margins_and_padding_compute_their_physical_partners
make -j2 suite SUITE=tests/suites/809-logical-margin-padding-shorthands-do-not-expand.cpp
one_suite: 1 suite(s) passed, each alone: logical_margin_and_padding_axis_shorthands_expand_to_physical_computed_values
make diff-computed
200 cases, 2646 graded answers, 36 excluded, 83 disagreements, 0 unanswered, 0 refusals
ledger    83 line(s); 83 disagreement(s) this run
ok: every graded answer agrees, and the ledger is exact
```

The original lane had 193 disagreements; the longhand mapping reduced that to
95. The current ledger has 83 after the independent computed-keyword fixes in
Phase 818. The remaining causes are listed in
[Finding 806](../findings/806-what-three-implementations-answer.md).
