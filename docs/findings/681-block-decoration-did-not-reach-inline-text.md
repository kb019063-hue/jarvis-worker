# Finding 681 — block text decorations did not reach inline descendants

Status: **resolved in Phase 681**, [`docs/phases/681-block-text-decoration-propagates-to-inline-descendants.md`](../phases/681-block-text-decoration-propagates-to-inline-descendants.md).

## The finding

`text-decoration` set on a block did not consistently reach its in-flow inline descendants. The property is not inherited, so a descendant's computed style could contain `none` even while an ancestor block had an underline, overline, or line-through to propagate. The painter read only the fragment's style for the decoration, losing the block-origin line across inline and nested block descendants.

## Why nothing noticed

The direct-text path copied decoration longhands from the immediate parent into generated text styles, and inline ancestors already had a fragment merge path. Those cases made block decorations appear supported while a child inline box with its own computed style exposed the gap. Existing coverage checked the lines and their appearance, but did not check propagation through a child declaring `none` or through a nested block.

## The rule it breaks

CSS Text Decoration 3 §2: decorations are propagated to in-flow descendants even though `text-decoration` is not inherited. Floats, out-of-flow boxes, and atomic inline-level boxes are propagation boundaries.

## Resolution

Phase 681 paints applicable block-origin decorations from their original computed styles, in ancestor order, without overwriting a descendant's own style. The standalone regression suite checks direct text, a child's `none`, a distinct child decoration, nested blocks, and float, absolute-positioned, and inline-block boundaries. Phase 683 separately merges decorations already present on fragment styles across adjacent fragments and intervening spaces. Folding propagated block origins into those runs remains open; `wavy` is sampled rather than drawn as a curve.
