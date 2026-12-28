# White space alone in a flex or grid container is no item

**Phase 1157, [finding 1157](../findings/1157-preserved-whitespace-became-a-flex-or-grid-item.md).**
Task: "White space alone that `white-space: pre` keeps is a flex or grid item"
([task](../tasks/1151-white-space-alone-that-pre-keeps-is-a-flex-or-grid-item.md)),
found on 16 December 2026 on the page `gt` while trying #1135. Measured
against Chromium 158.0.0 and baseline `main` (`97d3ec4`). Agent Pipit.

## What was wrong

Under CSS Flexbox 1 §4 and CSS Grid 1 §4, a contiguous run of a flex or grid
container's own text that holds only white space is not rendered (as if its
display were `none`), whatever `white-space` says.

`build_layout_tree` keeps whitespace-only `TextNode`s whenever `white-space`
preserves spaces or newlines (`pre`, `pre-wrap`, `pre-line`, `break-spaces`),
because inside an inline formatting context that white space takes up space or
breaks lines. `normalize_flex_children` and `normalize_grid_children` in
`src/layout/LayoutTree.cpp` then wrapped every in-flow `TextNode` run (other
than an inline generated box) in an anonymous block item. A preserved
whitespace-only run — alone in the container, leading before a child,
trailing after an element child, or sitting between two block items — therefore
became a full flex or grid item with its own line box.

That produced phantom 20px/30px/60px items in `flex`, `inline-flex`, `grid`,
and `inline-grid` containers (contributing extra `column-gap`s, extra rows,
non-zero container heights on empty-looking containers, and non-zero
shrink-to-fit widths in `inline-flex`/`inline-grid`).

## What changed

- `src/layout/LayoutTree.cpp` (`normalize_flex_or_grid_children`, shared by
  `normalize_flex_children` and `normalize_grid_children`): tracks
  `preceded_by_kept_text` across the container's child list.
  - Any in-flow non-text box or generated inline box clears `preceded_by_kept_text`.
  - Out-of-flow boxes break `current_anon` (matching Chromium 158, where
    `x<div style="position:absolute"></div>   <b>b</b>` keeps two text items
    with gaps around the space run) while preserving `preceded_by_kept_text`,
    so trailing white space after kept text stays kept across comments,
    `display: none`, or out-of-flow boxes.
  - Any raw `TextNode` where `!preceded_by_kept_text && is_all_whitespace(ch->text)`
    is skipped and not wrapped into an anonymous item or kept in `box->children`.
- Checked empty-layout paths (`LayoutBox::layout_flex`, `LayoutBox::layout_grid`)
  and intrinsic width measurement (`FloatTableLayout.cpp`): both handle the
  resulting empty item list cleanly; no changes needed there.
- `tests/suites/1157-white-space-alone-in-flex-or-grid-is-no-item.cpp`: 24
  assertions verified against Chromium 158 covering `grid`, `flex`,
  `inline-grid`, and `inline-flex` under `pre`, `pre-wrap`, `pre-line`, and
  `break-spaces`, shrink-to-fit widths, leading/trailing/between-item white
  space, `display: none`, `display: contents`, comments, `position: absolute`,
  and `&nbsp;`.

## How it was verified

- `make -j2 suite SUITE=white_space_alone_in_flex_or_grid_is_no_item`: PASSED.
- `make -j2 test`: All 1,043 engine test suites passed (and 114 cross-origin
  checks, 0 failures).
- `tools/watch/try.sh` against Chromium 158.0.0 and `main` (`97d3ec4`):
  - `gc` (18 lines): diffs `main 15 -> 10` (`mended 5, LOST 0`).
  - `gt` (1,153 lines): diffs `main 754 -> 729` (`mended 28, LOST 3`); all 3
    `LOST` lines are `inline-grid` `a space alone, white-space pre`
    `what comes after: top`, where `main` returned `20` solely from its phantom
    item while the `nothing` control is already `0` (Row 167,
    `1151-a-line-is-only-as-high-as-the-inline-flex-or-grid-on-it`), and all 3
    container heights mended `20 -> 0`.
  - Combinatorial 2,880-container matrix (`ws_full`, 4,321 lines across `flex`,
    `inline-flex`, `grid`, `inline-grid` × all 6 `white-space` values): diffs
    `main 1917 -> 486` (`mended 1,440, LOST 9`; all 9 `LOST` lines are
    `flex`/`inline-flex` `pre`/`pre-wrap`/`break-spaces` with `line-height: 30px`
    and `<b>a</b>  <b>b</b>`, matching the existing `normal`/`nowrap`/`pre-line`
    baseline `20` from un-blockified `<b>` items instead of `main`'s accidental
    phantom space item).
  - Targeted probes (`probe_ws`, `probe_ws2`, `probe_chars`, `probe_ws4`,
    `probe_ws5`, `probe_ws6`, `probe_fit`, `probe_oof`, `probe_oof2`,
    `suite_1157_oracle`): all with `LOST 0`.
- `make reference-diff` (35 pages, 308 boxes vs Chromium 158: 0 disagree),
  `make reftests`, `make wpt`, `make diff-trees`, `make diff-computed`,
  `make diff-style-api`, `make dom-conformance`, `make url-conformance`,
  `make conformance`, `make js-conformance`, `make diff-selectors`: all green.
- Performance benchmark on 4,000 `white-space: pre` whitespace-only flex/grid
  containers: `main` `[118, 123, 140]` ms -> `[79, 119, 93]` ms; 4,000 text
  flex/grid containers: `main` `[110, 117, 105]` ms -> `[104, 105, 100]` ms.
