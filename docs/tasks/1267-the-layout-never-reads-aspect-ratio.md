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

## Files

`src/layout/LayoutTree.cpp` and `src/layout/LayoutBox.cpp` (where a used size is
decided), `src/css/StyleResolver.cpp` (what the cascade hands layout)
