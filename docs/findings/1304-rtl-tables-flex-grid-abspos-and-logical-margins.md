# Finding 1304 — RTL placement of non-block formatting contexts, `dir`-before-logical settling, atomic inline bidi runs, and table surplus distribution

**Status: fixed** for all twelve rows of
[`docs/tasks/947-in-an-rtl-container-a-table-a-flex-container-and-a-box-with-no-inset-stand-at-the-left.md`](../tasks/947-in-an-rtl-container-a-table-a-flex-container-and-a-box-with-no-inset-stand-at-the-left.md)
and the related RTL flex/grid/inline-table/`bidi_rtl_reorders_inline_atomic_boxes`
cases measured alongside them.

**Severity:** in a 400px `direction: rtl` block on `origin/main`
(`2b9a8acdf`), a 160px `<table>` and `display: inline-table` stood at `x = 0`
instead of `240`, a `<table style="direction:rtl;margin-left:auto">` stood
at `0` instead of `300`, a `margin: 0 auto` table stood at `0` instead of
`150`, a 100px flex or grid container stood at `0` instead of `300`, an
`rtl` flex or grid container ran items from `0` instead of `300`, an
auto-inset `position: absolute` child of a `position: relative; direction: rtl`
block stood at `0` instead of `300`, a block with `dir="rtl"` resolved
`margin-inline-start` as `margin-left` before the `dir` hint applied, an
atomic inline after text on an `rtl` line stayed at `x = 0` because
`apply_bidi_to_line_impl` treated empty-text `InlineItem::Type::Text` boxes
as empty text runs instead of `U+FFFC`, and automatic tables with a
specified width split surplus evenly and clamped cells to declared widths.

**Found by:** the open task row above; the `inline-table` line-box/bidi
interaction and two out-of-scope Chromium 158 edge probes were observed
during phase verification (`fa2`: auto margins on flex items in RTL flex
containers; `ap_inl`: static position of an `abs` box whose static parent
is an inline `<span>`; `flex-wrap: wrap-reverse` RTL vertical spacing).

**What changed:** see
[`docs/phases/1304-rtl-tables-flex-grid-abspos-and-logical-margins.md`](../phases/1304-rtl-tables-flex-grid-abspos-and-logical-margins.md).
`StyleResolver.{hpp,cpp}` adds `Display::InlineTable` and applies the `dir`
presentational hint before `settle_axis("direction")`; `LayoutBox.cpp` runs
`resolve_in_flow_horizontal_margins` after flex/grid/table layout, aligns
flex/grid containers and auto-inset static positions under `direction: rtl`,
and maps empty-text atomic-inline/image fragments to `U+FFFC` in
`apply_bidi_to_line_impl`; `FloatTableLayout.cpp` distributes definite-width
automatic table surplus across auto columns first via `column_max` and lets
step 5 cells fill their column spans (`ignore_own_width = true`).

**Measured:** against Chromium 158.0.0 (`158.0.8127.0`) via
`tools/watch/chrome.sh`. On the 26-box task page (`t1..t7c2`), `origin/main`
(`2b9a8acdf`) disagreed on 24/26 boxes while the new tree matches Chromium 158
on 26/26 boxes (0 disagreements). `make -j2 suite SUITE=rtl_tables_flex_grid_abspos_and_logical_margins`
passes, `make render-conformance` reaches `87/87` with zero remaining
`known_failure` entries in `tests/render/reftests.json` (resolving
`bidi_rtl_reorders_inline_atomic_boxes`), `make reference-diff` agrees on
36/36 pages (321 boxes), and `make diff-computed` (2646 answers),
`make dom-conformance` (678/678), `make wpt` (9570/9824, 0 unlisted), and
`make bidi-conformance` (861,948/861,948) all pass with 0 disagreements.
