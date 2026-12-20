# Finding 1157 — Preserved white space alone became a flex or grid item

**Status: fixed.** Runs of a flex or grid container's own text that contain only
white space are no longer wrapped into anonymous flex or grid items, whatever
`white-space` says (CSS Flexbox 1 §4, CSS Grid 1 §4).

**Severity:** Every `flex`, `inline-flex`, `grid`, or `inline-grid` container
whose computed `white-space` preserves spaces or newlines (`pre`, `pre-wrap`,
`pre-line`, `break-spaces`) turned any whitespace-only child text run into a
real item with a line box: empty-looking `<div style="display:grid;white-space:pre"> </div>`
or indented markup around flex/grid children gained phantom 20px–60px tracks,
gaps, and shrink-to-fit widths.

**Found by:** The landing session on 16 December 2026 on page `gt` while
verifying #1135
([task](../tasks/1151-white-space-alone-that-pre-keeps-is-a-flex-or-grid-item.md)).

**What changed:** `normalize_flex_children` and `normalize_grid_children` in
`src/layout/LayoutTree.cpp` now share `normalize_flex_or_grid_children`, which
drops any raw `TextNode` where `!preceded_by_kept_text && is_all_whitespace(ch->text)`
instead of wrapping it in an anonymous block item. Trailing whitespace runs
immediately following a kept text run (even separated by collapsed DOM
comments, `display: none`, or out-of-flow boxes) remain kept as in Chromium 158.
The phase write-up is
[`docs/phases/1157-white-space-in-flex-and-grid-containers.md`](../phases/1157-white-space-in-flex-and-grid-containers.md).

**Measured:** In `tools/watch/try.sh` against Chromium 158.0.0 and `main`
(`97d3ec4`), the 2,880-container `white-space` matrix dropped from `1,917` to
`486` differences (`1,440` mended; `9` lost where `<b>a</b>  <b>b</b>` under
`line-height: 30px` previously borrowed 30px by accident from the phantom space
item), `gc` dropped from `15` to `10` (`5` mended, `0` lost), and `gt`
dropped from `754` to `729` (`28` mended, `3` lost on `inline-grid` `top` due to
open Row `1151-a-line-is-only-as-high-as-the-inline-flex-or-grid-on-it`).
All 1,043 unit suites and all reference/conformance differential lanes pass.
