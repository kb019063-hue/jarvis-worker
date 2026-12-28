# Finding 1279 — The cascade had the ratio and layout never asked for it

- **Phase:** [1279 — the layout reads `aspect-ratio`](../phases/1279-the-layout-reads-aspect-ratio.md)
- **Task:** [The layout never reads `aspect-ratio`: a box with a definite width takes no height from its ratio](../tasks/1267-the-layout-never-reads-aspect-ratio.md) (row 155)
- **Suite:** `tests/suites/1279-aspect-ratio-in-layout.cpp`
- **Date:** 2026-12-21

## What a page saw

Phase 1267 landed the grammar: `aspect-ratio: 16/9` parsed, the longhand was
in `all_longhands()`, `getComputedStyle` answered from the declaration. No
line of layout read any of it, so CSS Sizing 4 §5 never happened:

```html
<div style="width:200px; aspect-ratio:16/9">x</div>
```

```text
                     Chromium 158   main before   Phase 1279
the box's size         200 x 112.5      200 x 20      200 x 112.5
```

The other direction, a settled height giving the width, was worse: the same
box with `height:100px` and no width filled its containing block — 800 wide
in Chromium's answer of 177.77. And a replaced element ignored the property
both ways: a 96px square picture with `width:200px; aspect-ratio:3/1` stayed
200 by 200 where the browser has 200 by 66.66, and the same picture with
`aspect-ratio:3/1` and no width stayed 96 by 96 where the browser has 96 by
32.

## Why the fix had to know which widths are definite

The rule is asymmetric with the engine's own sizing: a *declared* width
(`width: 200px`) or a fill of a definite containing block is settled and
takes the transferred height, but a width the engine *measured* is not — an
`inline-block`'s shrink-to-fit, `width: fit-content`, a flex item's flex base
size, and everything under them. Chromium says so: a `width:50%` child of a
shrink-to-fit parent keeps 4.81 by 20, and a content-sized flex item keeps
9.64 by 20, while the same ratio in a grid item stretched to a 200px column
transfers to 112.5. So the parent records, in one bit of the flags word
(`LayoutBox` is 392 bytes against suite 423's 400-byte `static_assert`; a
plain member would pad to 400), whether the width it hands down was
measured — set in the block child loop, the flex sizing pass and the grid
area pass, read and cleared at the top of `layout()`, the entry every path
crosses.

The transfer is a floor, not a size: content taller than the ratio keeps its
height (a 300px child in a 200px-wide ratio box is 300 high, as Chromium
has it), and `min-height`/`max-height` clamp after it, maximum before
minimum. The width direction mirrors it — the transfer replaces a block's
fill and floors an `inline-block`'s shrink-to-fit (the line-based re-fit
inside `layout_inline_formatting_context` is a ceiling the transfer has to
get past: 177.78, not the line's 9.47) — and min/max-width clamp after.
An empty box the ratio gives a height does not collapse through it: its
margins go on collapsing, but the next sibling sits at y 122.5 under its
112.5, not at y 0.

## What the next reader should not expect

- No transfer when the height is `fit-content`, when the box is a flex or
  grid item's sibling in the main axis, or when the width was measured:
  those keep the size the algorithm gave. `height: fit-content` beside a
  ratio was not measured in Chromium and is gated off rather than guessed.
- The replaced-element work is `layout_image`'s: an `<iframe>` still takes
  its intrinsic pair in the branch above the picture's code.
- Three of the suite's rows are text measures that differ from Chromium's
  by 0.01 (`k1` 4.81/4.82, `w` and `fi` 9.64/9.63): the tolerance of 0.05
  covers them, and no decision rides on the hundredth.
