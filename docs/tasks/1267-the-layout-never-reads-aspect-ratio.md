# The layout never reads `aspect-ratio`: a box with a definite width takes no height from its ratio

Found by Phase 1267 while giving the property its grammar
(`docs/tasks/1267-aspect-ratio-is-a-ratio-with-spaces.md`). The grammar is in
place and `getComputedStyle` answers with it; nothing else in the engine names
the property — `grep -rn 'aspect-ratio' src/` finds the media-query feature of
that name, `all_longhands()`, the initial value and the grammar, and no layout
code at all.

So `width: 200px; aspect-ratio: 16/9` takes its content's height, where CSS
Sizing 4 §5 gives it 112.5px, and a replaced element with no intrinsic ratio
ignores it.

**Partly done in Phase 1335**
([phase](../phases/1335-the-layout-reads-aspect-ratio.md),
[finding](../findings/1335-the-layout-sized-a-ratio-box-as-if-the-property-were-not-there.md)):
the cascade stores the ratio (`ComputedStyle`'s `aspect_ratio_w`/`h` and the
`has`/`auto` flags) and the layout lays out by it — a definite width and an
auto height is the ratio high, a definite height transfers to the auto width,
the fill of a containing block is the width the ratio answers over, the ratio
follows `box-sizing`, the min/max clamps win, a ratio box neither
self-collapses nor collapses through, and a replaced element is sized by the
property's ratio where it names one and not `auto`. Nine of the fifteen probe
answers mended; the whole table is the browser's now, and the suite
(`tests/suites/1335-the-layout-reads-aspect-ratio.cpp`) pins all twenty of
its answers, sizes, `y`s and computed read-backs.

**Measure first**, in Chromium 158.0.0 through `tools/watch/chrome.sh`, before
any of it is written:

- a block with a definite width and `aspect-ratio: 16/9`, and the same with a
  definite height (which wins);
- `auto 16/9` and `auto` alone, and `aspect-ratio: 1` with `width: 200px`;
- `min-height`/`max-height` against the ratio, and a `box-sizing: border-box`
  box whose padding and border are inside the ratio;
- an `img` with no `width`/`height` attributes but an intrinsic ratio, and one
  with `aspect-ratio` overriding it;
- a percentage width against a shrink-to-fit parent, where the ratio makes the
  size definite in one axis only.

**Still open:** a `calc()` in the property lays out as `auto` —
`aspect-ratio: calc(16/9)` is 200x0 where Chromium 158.0.8127.0 applies the
calculation and answers 200x112.5; the read-back folds the `calc()` (Phase
1267) and the layout does not resolve it. An `auto <ratio>` on a picture
with no intrinsic size is unprobed.

## Files

`include/litebird/css/StyleResolver.hpp` (`ComputedStyle`'s ratio fields),
`src/css/StyleResolver.cpp` (`apply_longhand`'s `aspect-ratio` branch),
`src/layout/LayoutBox.cpp` (the block road's width and height steps, the
self-collapse and collapse-through checks, and the replaced road's ratio),
`tests/suites/1335-the-layout-reads-aspect-ratio.cpp`
