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

**Done in Phase 1279** ([phase](../phases/1279-the-layout-reads-aspect-ratio.md),
[finding](../findings/1279-the-layout-never-asked-for-the-ratio.md)): every
bullet above was measured in Chromium 158.0.8127.0 and is now the engine's
answer — the cascade stores the ratio (`auto` and `<ratio>`, math functions,
the keywords), a settled width takes the transferred height as a floor under
the content before `min-height`/`max-height` (content-box terms for a
content-box box, border-box terms for a `border-box` one), a settled height
replaces a block's fill and floors an `inline-block`'s shrink-to-fit before
`min-width`/`max-width`, an empty box does not collapse through the height it
was given, a written `<ratio>` without `auto` overrides a replaced element's
intrinsic ratio while `auto <ratio>` keeps it, and a width the engine
*measured* — shrink-to-fit, `fit-content`, a flex item's content basis —
transfers nothing, in the box or its children. 45 probe answers across four
rounds agree with Chromium to the hundredth; the suite pins 37 of them.

**Still open:** three edges beyond the row's list, none of them measured:
`height: fit-content` beside a ratio keeps the fit-content height (the gates
skip the transfer rather than guess); an `<iframe>` still sizes from its own
intrinsic pair in the branch above `layout_image`'s effective ratio; and a
table cell's children are laid with the default (definite) bit, so a
percentage chain through a content-sized cell still transfers.

## Files

`src/layout/LayoutBox.cpp` and `include/litebird/layout/LayoutBox.hpp`
(where a used size is decided, and the flag bit that says whether the width
was measured), `src/css/StyleResolver.cpp` and
`include/litebird/css/StyleResolver.hpp` (what the cascade hands layout),
`tests/suites/1279-aspect-ratio-in-layout.cpp` (the oracle's rows)

## Described in

`docs/phases/1279-the-layout-reads-aspect-ratio.md`,
`docs/findings/1279-the-layout-never-asked-for-the-ratio.md`
