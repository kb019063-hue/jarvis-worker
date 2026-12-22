# RTL horizontal placement of tables, flex and grid containers, out-of-flow static positions, logical margins under `dir`, and automatic table surplus distribution

**Phase 1304, [finding 1304](../findings/1304-rtl-tables-flex-grid-abspos-and-logical-margins.md).**
Task: "In an `rtl` container a table, a flex container and an absolutely positioned box with no inset stand at the left, and a block with `margin-inline-start` stands where one with `margin-left` does"
([task](../tasks/947-in-an-rtl-container-a-table-a-flex-container-and-a-box-with-no-inset-stand-at-the-left.md)).
Measured against Chromium 158.0.0 (`158.0.8127.0` via `tools/watch/chrome.sh`)
on the tree branched from `origin/main` (`2b9a8acdf`). Agent Pipit.

## What was wrong

1. **In-flow block-level margin equations stopped at `layout_block`.**
   Only `LayoutBox::layout_block` solved the CSS 2.1 §10.3.3 horizontal
   block-level equation (`auto` margins and adjusting `margin-left` vs
   `margin-right` by the containing block's `direction` when
   over-constrained). `layout_flex`, `layout_grid`, and `layout_table` did
   not run it, so a `<table>`, flex container, or grid container inside an
   `rtl` block — or a `<table style="margin-left:auto">` or `margin:0 auto`
   — stood at `x = 0` regardless of `auto` margins or containing-block
   direction. `resolve_in_flow_horizontal_margins` also wrongly rejected all
   `s.is_inline_block()` rather than `s.is_atomic_inline()`.
2. **`Display::InlineTable` was missing.**
   `apply_longhand` parsed `inline-table` as `Display::Table` with no
   inline outside display, `is_atomic_inline()` did not include it, and
   `inline_block_baseline()` treated everything except `InlineBlock` as
   flex/grid text-baseline rather than bottom margin edge for `InlineTable`.
3. **Flex and grid containers ignored `direction: rtl`.**
   `layout_flex` reversed row order and `justify-content` only for
   `flex-direction: row-reverse`, never XORed with `s.direction == Rtl`
   (CSS Flexbox §9), left `AlignItems::Stretch` on a column flex container
   using `FlexEnd` offset formulas when `rtl` (`2778`), and left out-of-flow
   flex children with negative `static_offset_y`. `layout_grid` always
   ordered columns left-to-right and aligned `FlexStart` to `0` instead of
   placing columns from right to left and flipping `FlexStart`/`FlexEnd` on
   the inline axis under `direction: rtl`.
4. **Static horizontal position of out-of-flow boxes ignored `direction: rtl`.**
   In `resolve_out_of_flow_positions`, the `horizontal-tb` branch always
   aligned an auto-inset `position: absolute`/`fixed` box to
   `static_parent->dimensions.content.x + margin_left + border.left + padding.left`
   instead of the inline-start (right) edge when `static_parent->style->direction == Direction::Rtl`,
   and when text preceded an atomic inline (`inline-table`, `inline-block`,
   `inline-flex`, `ImageNode`) on an `rtl` line, `apply_bidi_to_line_impl`
   saw `fragment.is_text == true` with empty `fragment.text`, dropping the
   fragment instead of emitting `U+FFFC` and shifting `frag.box`.
5. **`dir` attribute hints ran after `settle_axis("direction")`.**
   In `StyleResolver::resolve_style`, `<div dir="rtl">` applied its `dir`
   hint at the end of `resolve_style`, after `settle_axis("direction")` and
   declaration application had already mapped `margin-inline-start` to
   `margin-left`.
6. **Table column surplus distribution divided equally and clamped cells.**
   In `FloatTableLayout::layout_table`, `width >= 0` tables skipped
   percentage resolution inside step 4 (resolving percentages after equal
   expansion), divided surplus equally across all columns instead of
   growing `auto` columns toward `max-content` then proportionally before
   fixed/percent columns (CSS 2.1 §17.5.2.2), and step 5 omitted
   `ignore_own_width = true` for auto-layout cells so expanded cells
   clamped back to their declared widths (`300px` table with `100px` +
   auto cell gave `104.4px` and `116px` instead of `100px` and `200px`;
   `100%` table with `100px` + `60px` cells gave `100px` and `60px`
   instead of `250px` and `150px`).

## What changed

- **`include/litebird/css/StyleResolver.hpp` & `src/css/StyleResolver.cpp`**:
  Added `Display::InlineTable`, parsed `inline-table` with `inline_outside = true`,
  blockified `InlineTable` to `Table` on floated/out-of-flow boxes (matching
  `DomStyleBindings.cpp` `"inline-table"` mapping), updated
  `is_table`/`is_inline_table`/`is_inline_block`/`is_block_level`/`is_atomic_inline`,
  and settled the `dir` presentational hint before `settle_axis("writing-mode")`
  and `"direction"`.
- **`src/layout/LayoutBox.cpp`**:
  - Extracted `resolve_in_flow_horizontal_margins` (guarding on
    `s.is_atomic_inline()` rather than `is_inline_block()`) and invoked it
    after `layout_flex`, `layout_grid`, and `layout_table` as well as
    `layout_block`.
  - Updated `layout_flex` so row main-axis direction and `justify-content`
    flip XOR with `s.direction == Direction::Rtl`, column-flex
    `AlignItems::Stretch` falls through to `FlexStart`, and out-of-flow
    flex children zero negative `static_offset_y`.
  - Updated `layout_grid` so RTL places columns from right to left,
    computes spanned area origin at the leftmost track `col_x[ce - 1]`,
    and flips `FlexStart`/`FlexEnd` on the inline axis.
  - Updated `resolve_out_of_flow_positions` to align `horizontal-tb`
    auto-inset static positions to `static_parent`'s content right edge when
    `static_parent->style->direction == Direction::Rtl`.
  - Added `fragment_is_text_run` in `apply_bidi_to_line_impl` so empty-text
    `is_atomic_inline()` / `ImageNode` fragments take the `U+FFFC` non-text
    path and preserve `source.rect.width` instead of being dropped after text
    on RTL lines.
  - Restricted `inline_block_baseline` font-baseline synthesis to
    `is_inline_flex() || is_inline_grid()`, keeping empty `inline-table` at
    bottom margin edge like `inline-block`.
- **`src/layout/FloatTableLayout.cpp`**:
  Hoisted `col_has_fixed` / `col_has_percent`, computed `column_max` in step
  3b for definite-width automatic tables as well, resolved `%` columns/cells
  against `target - grid_spacing_x * (N + 1)` before surplus distribution,
  distributed surplus across `auto` columns first (`max-content` then
  proportional) before `fixed` / `all` columns, and set `ignore_own_width = true`
  for all cells in step 5.
- **`tests/`**:
  Updated `tests/suites/1112-table-cell-user-agent-padding.cpp:36` from
  Chromium-differing `"0px|20|14|28|18"` to `"0px|24|14|28|18"` (cell fills
  its 24px column track), updated `tests/test_suite.cpp:14347` `quarter` cell
  width expectation from `75.0f` to `72.5f` (`25%` of `300 - 5*2 = 290px`
  UA border-spacing, verified against Chromium 158), removed the resolved
  `known_failure` entry on `bidi_rtl_reorders_inline_atomic_boxes` in
  `tests/render/reftests.json`, and added
  `tests/suites/1304-rtl-tables-flex-grid-abspos-and-logical-margins.cpp`.

## Verification

- `make -j2 suite SUITE=rtl_tables_flex_grid_abspos_and_logical_margins`: PASS
  (all 12 task cases, `dir="rtl"` logical margin, RTL over-constrained
  block/flex/grid/table margins, flex/grid RTL justification & spans,
  RTL `<caption>`, RTL `position:relative` + `position:absolute`, `inline-table`
  blockification, and RTL atomic inlines after text & bidi visual order).
- On task probe `p1304` (26 boxes covering all 12 rows of `docs/tasks/947`),
  `origin/main` (`2b9a8acdf`) disagreed with Chromium 158 on 24 of 26 boxes;
  this tree matches Chromium 158 on 26/26 boxes (0 disagreements).
- `make -j2 test`: 1,150/1,150 engine suites + 114/114 cross-origin checks PASS
  (before adding suite 1304; full suite run repeated before push).
- `make render-conformance`: 87/87 `reftests.json` (0 remaining `known_failure`),
  41/41 `body-origin.json`, 45,016/45,016 Canvas `toDataURL`.
- `make reference-diff`: 36/36 pages, 321/321 boxes, 0 disagreements.
- `make reftests`: 502 pairs (367 agree, 135 disagree, pinned `d4717eda0cb8`).
- `make diff-computed` (200/2646), `make diff-style-api` (200/4340),
  `make diff-declarations` (200/5937), `make diff-rules` (200/7706),
  `make diff-selectors` (5542), `make diff-values` (200/5626),
  `make diff-vars` (200/2981): 0 disagreements.
- `make dom-conformance` (678/678), `make wpt` (9570/9824, 0 unlisted),
  `make bidi-conformance` (861,948/861,948), `make conformance` (1,973/1,973),
  `make url-conformance` (1,188/1,188), `make diff-trees` (6,000/6,000).
