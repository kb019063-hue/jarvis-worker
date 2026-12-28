# An `inline-flex` or `inline-grid` box is laid out as a block-level box: it is as wide as its containing block

**Done in Phase 1181** ([phase](../phases/1181-inline-flex-and-inline-grid-are-laid-out-as-block-level-boxes.md),
[finding](../findings/1181-inline-flex-and-inline-grid-are-laid-out-as-block-level-boxes.md)):
the box is an atomic inline-level one on its parent's line, as wide as its
content — `6.02` against Chromium 158.0.8127.0's `6.03` on all four width
cases (the font advance's hundredth, the same the `inline-block` control
gives), `19.27` against `19.28` for the box with the inline `::before` — and
the line that holds one is at least as high as the block's `line-height`.
Re-measured and claimed 17 December 2026; the cause below was still in the
engine this morning.

**Still open:** the box's height through an inline element it holds: with
`font: 10px/12px monospace` in the block, `<div style="display:inline-flex">
<span>s</span></div>` is `12.5px` high in the engine and `12px` in Chromium
158.0.8127.0 — the item's own line boxes, the same on a `display: flex`
container, so a line-height of an inline element that is a flex item and not
the box's outside display. Measured 17 December 2026 on this pull request's
head. The width cases above were `300px` against `6.03px` and `300px`
against `19.28px` until Phase 1181; they were measured on 11 December 2026
on `main`.

## Files

`include/litebird/css/StyleResolver.hpp` (the `Display` enum),
`src/css/StyleResolver.cpp` (`display`), `src/layout/LayoutBox.cpp`
(`layout_flex`, `layout_grid`, the shrink-to-fit of an inline-level box),
`src/layout/LayoutTree.cpp`, `tests/suites/`

## Described in

CSS Display 3 §2.1 and §2.4 (`inline flex` and `inline grid` are inline-level);
CSS Flexbox 1 §3; CSS Grid 1 §3;
[`display`'s inline-`*` keywords read `block`](806-displays-inline-keywords-read-block.md);
`docs/phases/990-a-block-level-generated-box-is-in-the-elements-flow.md`, §4

## Note

Found through the `inline-flex` host of the landing session's page: 270 of its
294 width lines are wrong here and all 294 on `main`. Phase 848 made the computed
`display` the pair; this is the layout's half. Start from `layout_flex`, which
gives the container the containing block's width when its own is `auto`,
whatever its outside display is.
