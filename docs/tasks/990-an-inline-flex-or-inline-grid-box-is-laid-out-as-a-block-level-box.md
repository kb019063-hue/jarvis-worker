# An `inline-flex` or `inline-grid` box is laid out as a block-level box: it is as wide as its containing block

**Still open:** `<div style="display:inline-flex">x</div>` in a block 300px
wide with `font: 10px/12px monospace` is `300px` wide in the engine and
`6.03px` in Chromium 158.0.8127.0; `display: inline-grid` the same, and
`<div style="display:inline-flex"><span>a</span></div>` with an inline
`::before` of `content: "x"` `300px` against `19.28px`. `getComputedStyle`
answers `inline-flex` and `inline-grid` in both since Phase 848, and the layout
reads `Display::Flex` and `Display::Grid`: the engine's `Display` has no inline
form of the two. Measured on 11 December 2026 on this pull request's head and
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
