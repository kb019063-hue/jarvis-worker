# HTML table-cell padding in layout

Phase 990 found that a plain HTML `td` answered `1px` padding but was laid out
without it. Simply adding that padding to the layout UA sheet was not safe:
Chromium 158 reports `0px` for `padding: revert`, and the naive change lost
106 previously correct readings on the first comparison.

HTML cell padding now enters both the layout and computed-style cascades as a
presentational hint. The nearest HTML table's `cellpadding` supplies it; an
absent or empty attribute gives 1px. The hint is below author CSS and outside
the UA values restored by `revert`. An inline `revert-layer` falls back to
the stylesheet's cell padding, and an unlayered stylesheet's to the hint.
This is also applied to HTML cells outside a table and does not give an SVG
cell or an arbitrary `display: table-cell` the HTML hint. Table-cell
intrinsic requirements account for border-box sizing and content floors.
Collapsed borders retain fractional half-edges in layout and DOM geometry,
while the perimeter painter still draws the whole border.

## Verification

`make -j2 suite SUITE=tests/suites/1112-table-cell-user-agent-padding.cpp`
and `make -j2 asan-suite SUITE=tests/suites/1112-table-cell-user-agent-padding.cpp`
pass. `make -j1 fuzz` finishes with zero findings (including 400 parser
mutations, 600 XML mutations and 2,400 media cases). `make test` passes 1,006
engine suites. HTML is 1,973/1,973, JS
1,154/1,158, DOM 678/678, URL 1,188/1,188, XML 1,718/1,718, and WPT
9,570/9,824 with no unlisted failures. `make diff-trees` and `make diff-xml`
report zero differences from their stated references. `make reftests` now
reports 364 of 502 pairs agreeing and exactly 138 ledgered disagreements: the
`background-multiple-layers-table-cell` pair is newly fixed, and its paid
entry was removed with `make reftests-write`.

Against Chromium 158 and baseline `d6b9722fe16f05dad591ce87bfd4679f256ac221`,
`tools/computed/1112-table-cell-padding-probe.py` generates 624 combinations
of cell tag, spacing, collapsed borders, `cellpadding`, CSS sizing and
padding declarations: 9,361 readings, 1,742 mended and **zero lost**. The
cascade generator `1112-cell-cascade-probe.py` compares 1,297 readings across
rules, inline styles, importance and cascade keywords: 423 mended and zero
lost. The grid generator `1112-table-neighbours-probe.py` reads 961 values
across multiple cells, spans, RTL, fixed and automatic table widths, collapsed
and separate borders: 666 mended and zero lost. Generate each page in a build
directory, put the baseline binary in `$WATCH_STATE/pm/litebird`, and run
`WATCH_STATE=... TRY_LOT=... tools/watch/try.sh DIRECTORY/cells` (or `cascade`
or `neighbours`); each reading is graded separately.

## Still open

These comparisons are not a complete implementation of table layout or CSS
cascade layers. On the first page 206 answers still differ, including some
logical-padding and display-none geometry. A border-box cell with a 20px
specified width and a 20px child can have a 20px cell rectangle where
Chromium gives 24px, although the table's content floor is 28px in both.
The multi-cell page has 174 differing readings, and the cascade page has six.
The earlier percentage-width layout remains different as well: a quarter cell
in a 300px, four-column table reads 77px instead of Chromium's 72.5px.
