# Phase 809 — logical margins and padding map to physical computed sides

Phase 806's computed-style differential found logical margin and padding
longhands whose mapped physical computed values stayed at `0px`. Phase 789
mapped logical insets in `horizontal-tb`; it did not measure vertical inset
mapping. This phase closes the margin/padding longhand task without changing
layout.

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

When both spellings name one side, both references return the winning
cascaded value through either spelling. Inline declaration order and stylesheet
source order choose the later declaration at equal cascade priority; a more
specific declaration and `!important` retain their normal cascade precedence.
A physical `margin` or `padding` shorthand also participates through its
expanded physical longhands.

The older SVG writing-mode keywords already accepted by this engine were
measured separately in Chromium: `lr`, `lr-tb`, `rl` and `rl-tb` serialize as
`horizontal-tb`; `tb` and `tb-rl` serialize as `vertical-rl`. The mapping uses
those corresponding sides. jsdom 31 throws `TypeError: Cannot read properties
of undefined (reading '0')` while computing any of these legacy values, so
those cases have Blink evidence only; the modern modes above are the
cross-checked cases.

## What changed

`computed_longhand` now derives the physical/logical partner from the computed
writing mode and direction for all five modern modes (and the accepted legacy
aliases). A per-entry application order preserves the cascade winner across
logical and physical spellings, including values expanded from physical
shorthands. The change is CSSOM-only: no layout positioning, box sizing or
used values are changed. Logical inset mapping remains a separate path.

The regression suite covers logical-only and physical-only declarations for
all five modern modes in LTR and RTL, horizontal RTL controls, empty and zero
values, inline and stylesheet alias conflicts, specificity and importance,
physical shorthand conflicts, and two legacy writing-mode controls.

## How it was verified

```
make -j2 suite SUITE=tests/suites/809-logical-margins-and-padding-compute-their-physical-partners.cpp
one_suite: 1 suite(s) passed, each alone: logical_margins_and_padding_compute_their_physical_partners
```

The measured modern-mode/reference probe produced 25 identical output lines in
jsdom and Chromium, and after the change Litebird matched all 25. The two
physical-shorthand cases in a separate four-case probe confirmed that the
physical `margin` and `padding` shorthands share the same winner with a mapped
logical longhand in both references and the engine.

The pinned computed-style lane remains an independent check of its 200 cases;
its current disagreement ledger is documented with the remaining causes in
[Finding 806](../findings/806-what-three-implementations-answer.md). The
separate logical margin/padding shorthand expansion gap found while probing is
tracked as its own task; this phase does not claim to fix it.
