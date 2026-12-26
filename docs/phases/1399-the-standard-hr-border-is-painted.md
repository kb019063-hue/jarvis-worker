# Phase 1399 — the standard user-agent `hr` border is painted

Task 873, step 5 only. Step 4's remaining presentation rules are still open;
this phase does not change them.

## What was wrong

`hr` was already a block in layout from Phase 1229, but the layout user-agent
sheet in `StyleResolver.cpp` had no `hr` border rule. The separate,
script-facing defaults in `DomStyleBindings.cpp` already gave `hr` a 1px
inset border and gray color, so `getComputedStyle` reported the standard
appearance while the layout style used by painting did not. The bitmap
renderer already knew how to paint inset borders (Phase 512); it had no
border to paint for this layout box.

## Change

The layout sheet now gives `hr` `border-style: inset`, `border-width: 1px`,
and `color: gray`, matching the relevant standard defaults. The `color`
rule supplies the `currentColor` used by the default border color. No margin,
overflow, or other element presentation rules were added; step 4 remains out
of scope.

The new `tests/suites/1399-hr-has-the-user-agent-border.cpp` checks the four
used border styles and widths, the gray element and border colors, the 42×2
border box for 40px content width, and the center pixels (`#404040` on top,
`#bfbfbf` on bottom). `tests/render/reftests.json` adds a standalone pixel
case with author positioning and width but no author border declaration. The
existing Phase 1229 flow test now expects the following paragraph at y=582:
the 1px top and bottom borders add 2px to the zero-content `hr` box.

## Verification

- `make -j2 test`: **1224/1224** engine suites passed; cross-origin
  Window/Location suite: **114/114** checks passed.
- `make -j1 render-conformance`: **92/92** pixel pages passed;
  `body-origin`: **41/41**; canvas `toDataURL`: **45016/45016** checks
  agreed (45008 pixels read back by the independent PNG reader).
- `make -j1 reftests`: **502** pairs rendered; **368** agreed and **134**
  disagreed, exactly the **134** entries in the existing ledger; **0** could
  not be graded.
- `make -j1 suite SUITE=tests/suites/1399-hr-has-the-user-agent-border.cpp`:
  **1/1** suite passed.

## Still open

Task 873, step 4: the layout sheet's lines and colors for `u`, `ins`, `s`,
`del`, `mark`, `a[href]`, and `code`. This phase closes only step 5.
