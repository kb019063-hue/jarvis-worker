# Phase 783 — implicit grid columns

Task: the implicit-column part of [task 704](../tasks/704-the-reference-engine-laid-out-differently.md); finding 783.

A column line beyond the explicit template was clamped into its last column.
In Chromium 158, two 100px tracks, an 8px gap and a `grid-column:3` item start
that item at x=216; before this work the engine placed it at x=108.

## Change

Grid placement grows the column count for definite positions and automatic
spans. Row-locked items can add columns before the remaining items are placed;
their sparse row cursors do not advance the later placement cursor. Implicit
columns use the `grid-auto-columns` pattern, repeating it as needed. The
longhand uses the existing `grid-auto-rows` parser; invalid declarations do not
replace an earlier value. Column sizing now follows placement, includes
single-track implicit auto minimum contributions, expands flex tracks, and
then stretches auto-max tracks with remaining space. Fixed columns do not
shrink when tracks overflow the container.

## Measured

`python3 tools/reference/diff_reference.py --binary build/litebird --write
--verbose`: 31 pages, 220 graded boxes, 31 pages agree, no boxes disagree.
The new `tests/reference/corpus/grid-implicit-columns.html` contains 40 boxes;
no previously agreeing page was lost. In particular, Chromium and the engine
place a 50px item in the third column of `1fr 1fr` at x=750 in an 800px grid,
and a second row-locked item after a 100px column and an 8px gap at x=108 in
a 60px implicit column. The same page covers fixed cyclic tracks, gaps,
spanning, no template, and automatic placement.

`make -j2 suite SUITE=tests/suites/783-a-grid-item-past-the-last-column-makes-an-implicit-one.cpp`
passes. The focused suite covers placement, repeating sizes, invalid and reset
values, flex tracks and overflow as well as the reference cases.

## Still open

- Named lines, negative lines before the explicit grid, and the `grid` shorthand
  remain outside this change. Dense and column-directed auto-flow are not
  implemented here.
- The shared auto-track parser currently treats percentage and `fr` values as
  auto; it does not implement their sizing for implicit columns or rows.
- Intrinsic contributions of items spanning several tracks and full bounded
  `minmax()` distribution are approximations. Explicit auto-track intrinsic
  sizing is not addressed. The current `justify-content` representation maps
  normal and start to the same value, so their auto-track stretch behavior
  cannot be distinguished.
- Row spans have independently observed row-height discrepancies (for example,
  a 20px item spanning two auto rows with an 8px gap); that is not a column
  placement fix.

The user-agent cap on implicit column line/span allocation is 1000 tracks
(CSS Grid §5.4 permits a limit), so an extreme line number does not allocate
billions of columns. At that limit further row-locked items can overlap.

The focused suite, copied to an `origin/main` checkout, fails its first
implicit-column assertion (x=216); this is the negative control.

## Checks on the merged tree

- `make -j2 all && make -j2 test`: 807 suites and 114 cross-origin checks pass.
- `make -j2 conformance`: 1973/1973; `js-conformance`: 1154/1158;
  `dom-conformance`: 678/678; `url-conformance`: 1188/1188;
  `xml-conformance`: 1718/1718.
- `make -j2 wpt`: 9570/9824, all 254 remaining failures listed.
- `make -j2 diff-trees`: 6000 generated pages agree with corrected parse5;
  `make -j2 diff-xml`: 4000 generated documents, 0 differences, and 3000
  round-trip trees agree. The latter used lxml in a temporary virtualenv.
- `make -j2 fuzz`: passes, including 2400 media inputs and 5009 color inputs.
- `python3 tools/ci/check_numbers.py`, `check_docs.py --base origin/main`,
  `check_rows.py`, and `check_suites.py`: pass.
