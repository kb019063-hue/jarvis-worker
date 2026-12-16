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
while the perimeter painter still draws the whole border. After the first
landing trial, a winning padding declaration whose variable is missing now
uses the initial padding rather than exposing the lower-priority hint, and a
positive collapsed border is rounded to whole CSS pixels before it is halved.
After Phase 1113 landed, its height-only suite was made explicit about zero
cell padding: Chromium reports 20px and 40px for the one- and two-row controls
with `padding:0`, and 22px and 44px without it.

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

Lander's first trial of head `1d51bec` found 26 losses: 22 from an
unresolved variable and four from fractional collapsed borders. The follow-up
suite covers both, including a table border, a cell border, a side-only
variable, and explicit fallbacks. The landing session's 2,590-reading `cp`
page, compared against that returned head, mends 81 readings with no losses.
On Lander's exact main `808034d` and its merge with the corrected head, the
same page has 935 mended and zero lost (main differs on 1,840 of 2,590
readings; the merge on 905). `tools/computed/1112-table-cell-return-probe.py` exercises 630 cases of
padding variables, author rules, inline declarations, `cellpadding`, and
fractional cell/table borders: 5,041 readings, 477 mended, none lost against
that same head. The original three generator pages lose nothing on the follow-up.

Lander's second trial also found seven bottom-caption readings (the outside
half of a 3px collapsed border was omitted) and one following-block reading
(the cell padding exposed missing `border`/`cellspacing` table hints). The
caption is placed beyond that half-edge. The legacy attributes are applied
as presentational hints in both cascades; author overrides, revert, an
unresolved spacing variable, and the empty `rules` grid have controls in the
suite. The broader `rules`/border model remains incomplete (for example,
cell border color under `bordercolor` and some row-group borders).

On main `e259f78` with Chromium 158, Lander's `cp`, `th`, `er`, and `colw`
respectively mend 935/2,590, 415/8,283, 441/4,867, and 0/1,297 readings,
all with zero lost. `tools/computed/1112-table-legacy-cascade.{html,js}` adds
12,881 separate attribute, author override and height readings: 5,158 mended,
zero lost. The suite includes both exact returned cases.

After the second return all 1,032 engine suites and 114 cross-origin checks,
conformance, WPT, reftests, tree differentials, focused ASan, and serial
fuzz passed. An initial sanitizer compilation was killed while normal checks
ran concurrently; retrying it without a competing build passed. Five paired
single-core `--dump-layout` timings against `e259f78` (ms, medians): 300
50-cell tables 406/400, 300 collapsed 50-cell tables 490/518, 20,000 divs
533/558, and one 15,000-cell table 411/415. Three paired computed-style
trials used Lander's five rows; medians were 58/57, 505/529, 361/341,
374/373, and 245/253 ms. The `cellpadding=3` row's answer intentionally
changes from 2,000 to 6,000.

## Still open

These comparisons are not a complete implementation of table layout or CSS
cascade layers. On the first page 206 answers still differ, including some
logical-padding and display-none geometry. A border-box cell with a 20px
specified width and a 20px child can have a 20px cell rectangle where
Chromium gives 24px, although the table's content floor is 28px in both.
The multi-cell page has 174 differing readings, and the cascade page has six.
The earlier percentage-width layout remains different as well: a quarter cell
in a 300px, four-column table reads 77px instead of Chromium's 72.5px.

On the merged main through `284f44a`, the corrected height control and cell
suite pass, as do all 1,023 engine suites, the focused ASan suite, serial fuzz,
conformance, WPT, both tree differentials and reftests. The Lander `cp` page
still reads 935 mended, 0 lost against its exact `808034d` main baseline.
